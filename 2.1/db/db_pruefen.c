/* PS5 Cleanup - SQLite-Prüfung der Spieldatenbanken, ganz im Arbeitsspeicher - siehe db_pruefen.h
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Dateiformat nach https://sqlite.org/fileformat2.html (Abschnitte "The Database Header", "The Rollback Journal",
 * "The WAL File Format", "Checksum Algorithm").
 */
#include "db_pruefen.h"
#include "db_unbenutzt.h"
#include "sqlite/sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const unsigned char JOURNAL_KENNUNG[8] = { 0xd9, 0xd5, 0x05, 0xf9, 0x20, 0xa1, 0x63, 0xd7 };


static unsigned long be32(const unsigned char *p) { return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3]; }
static unsigned long le32(const unsigned char *p) { return ((unsigned long)p[3] << 24) | ((unsigned long)p[2] << 16) | ((unsigned long)p[1] << 8) | p[0]; }

/* Prüfsumme des WAL (fileformat2 "Checksum Algorithm"): über 32-Bit-Wörter, paarweise, fortlaufend */
static void wal_summe(const unsigned char *d, size_t n, int gross, unsigned long *s1, unsigned long *s2)
{
    for (size_t i = 0; i + 8 <= n; i += 8) {
        unsigned long x0 = gross ? be32(d + i) : le32(d + i), x1 = gross ? be32(d + i + 4) : le32(d + i + 4);
        *s1 = (*s1 + x0 + *s2) & 0xFFFFFFFFUL;
        *s2 = (*s2 + x1 + *s1) & 0xFFFFFFFFUL;
    }
}

static int fehler(db_ergebnis *e, int art, const char *t)
{
    e->ergebnis = art;
    snprintf(e->grund, sizeof e->grund, "%s", t);
    for (char *q = e->grund; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
    return art;
}

/* PRAGMA integrity_check: 1 = genau eine Zeile "ok". NEU 2.1 (F-088, #3674): auch 1, wenn SQLite nur unbenutzte Seiten nennt (db_unbenutzt.h) -
 * unbenutzt = wie viele. Ohne Zahl in der Klammer hört SQLite nach 100 Meldungen auf und ein echter Fehler dahinter bliebe ungesehen. */
static int integritaet(sqlite3 *db, char *grund, size_t gl, int *unbenutzt)
{
    sqlite3_stmt *st = NULL;
    grund[0] = 0;
    if (sqlite3_prepare_v2(db, "PRAGMA integrity_check(1000000)", -1, &st, NULL) != SQLITE_OK) { snprintf(grund, gl, "integrity_check: %s", sqlite3_errmsg(db)); return 0; }
    int zeilen = 0, ok = 0, rc, leer = 0;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        const char *z = (const char *)sqlite3_column_text(st, 0);
        zeilen++;
        if (zeilen == 1 && z && !strcmp(z, "ok")) { ok = 1; continue; }
        int u = db_nur_unbenutzt(z);
        if (u > 0) { leer += u; continue; }
        char t[300]; snprintf(grund, gl, "integrity_check: %s", db_erster_fehler(z, t, sizeof t)); break;   /* den echten Fehler nennen, nicht die Seiten davor */
    }
    if (rc != SQLITE_DONE && !grund[0]) snprintf(grund, gl, "integrity_check: %s", sqlite3_errmsg(db));
    sqlite3_finalize(st);
    if (unbenutzt) *unbenutzt = leer;
    return rc == SQLITE_DONE && ((zeilen == 1 && ok) || (!ok && leer > 0));
}

/* Speicher-Datenbank aus den Bytes b/bn (b wird übernommen, mit sqlite3_malloc64 angelegt) */
static sqlite3 *oeffne_speicher(unsigned char *b, size_t bn, char *grund, size_t gl)
{
    sqlite3 *db = NULL;
    if (sqlite3_open_v2(":memory:", &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "SQLite: %s", db ? sqlite3_errmsg(db) : "kein Speicher"); sqlite3_close(db); sqlite3_free(b); return NULL;
    }
    int rc = sqlite3_deserialize(db, "main", b, (sqlite3_int64)bn, (sqlite3_int64)bn, SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE);
    if (rc != SQLITE_OK) { snprintf(grund, gl, "SQLite deserialize: %s", sqlite3_errmsg(db)); sqlite3_close(db); return NULL; }
    return db;
}

int db_pruefen(const unsigned char *d, size_t n, const unsigned char *wal, size_t wn,
               const unsigned char *jr, size_t jn, int mit_bild, db_ergebnis *e)
{
    memset(e, 0, sizeof *e);
    if (!d || n < 100 || memcmp(d, "SQLite format 3", 16) != 0) return fehler(e, DB_FEHLER, "kein SQLite-Dateikopf");
    unsigned ps = ((unsigned)d[16] << 8) | d[17];
    unsigned seite = ps == 1 ? 65536u : ps;
    if (seite < 512 || seite > 65536 || (seite & (seite - 1))) return fehler(e, DB_FEHLER, "Seitengröße ungültig");
    if (n % seite) return fehler(e, DB_FEHLER, "Dateigröße kein Vielfaches der Seitengröße");
    e->seitengroesse = seite;
    e->modus = d[18];

    /* 1. Rollback-Journal: Kennung am Anfang = Schreibvorgang lief gerade (heißes Journal) */
    if (jr && jn >= 8 && memcmp(jr, JOURNAL_KENNUNG, 8) == 0)
        return fehler(e, DB_SCHREIBT, "Rollback-Journal mit Kennung vorhanden - die Konsole schreibt gerade in diese Datenbank");

    /* 2. Arbeitskopie im Speicher (SQLite gibt sie beim Schließen frei) */
    size_t bn = n;
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) return fehler(e, DB_FEHLER, "kein Arbeitsspeicher");
    memcpy(b, d, n);

    if (wal && wn > 0) {
        if (wn < 32) { sqlite3_free(b); return fehler(e, DB_FEHLER, "WAL-Datei kürzer als ihr Kopf"); }
        unsigned long magie = be32(wal);
        if (magie != 0x377f0682UL && magie != 0x377f0683UL) { sqlite3_free(b); return fehler(e, DB_FEHLER, "WAL-Datei ohne gültige Kennung"); }
        int gross = magie & 1;
        unsigned long wps = be32(wal + 8);
        if (wps != seite) { sqlite3_free(b); return fehler(e, DB_FEHLER, "WAL-Seitengröße passt nicht zur Datenbank"); }
        unsigned long s1 = 0, s2 = 0;
        wal_summe(wal, 24, gross, &s1, &s2);
        if (s1 != be32(wal + 24) || s2 != be32(wal + 28)) { sqlite3_free(b); return fehler(e, DB_FEHLER, "WAL-Kopf: Prüfsumme falsch"); }
        unsigned long salz1 = be32(wal + 16), salz2 = be32(wal + 20);
        size_t rahmen = 24 + (size_t)seite;
        /* erst nur prüfen: bis zu welchem Eintrag ist alles gültig, wo liegt der letzte Abschluss */
        int gueltig = 0, letzter_abschluss = -1; unsigned long db_seiten = 0;
        for (size_t o = 32; o + rahmen <= wn; o += rahmen) {
            const unsigned char *f = wal + o;
            if (be32(f + 8) != salz1 || be32(f + 12) != salz2) break;
            wal_summe(f, 8, gross, &s1, &s2);
            wal_summe(f + 24, seite, gross, &s1, &s2);
            if (s1 != be32(f + 16) || s2 != be32(f + 20)) break;
            if (be32(f) == 0) break;
            if (be32(f + 4) != 0) { letzter_abschluss = gueltig; db_seiten = be32(f + 4); }
            gueltig++;
        }
        int gesamt = (int)((wn - 32) / rahmen);
        e->wal_eintraege = letzter_abschluss + 1;
        e->wal_verworfen = gesamt - e->wal_eintraege;
        if (letzter_abschluss >= 0) {
            size_t neu = (size_t)db_seiten * seite;
            unsigned char *nb = sqlite3_realloc64(b, neu > bn ? neu : bn);
            if (!nb) { sqlite3_free(b); return fehler(e, DB_FEHLER, "kein Arbeitsspeicher"); }
            b = nb;
            if (neu > bn) memset(b + bn, 0, neu - bn);
            for (int i = 0; i <= letzter_abschluss; i++) {
                const unsigned char *f = wal + 32 + (size_t)i * rahmen;
                unsigned long pg = be32(f);
                if (pg > db_seiten) continue;   /* Seite hinter dem Ende der abgeschlossenen Datenbank */
                memcpy(b + (size_t)(pg - 1) * seite, f + 24, seite);
            }
            bn = neu;
        }
    }
    /* SQLite kann eine Speicher-Datenbank nicht im WAL-Modus öffnen - in der ARBEITSKOPIE auf Rollback umstellen
     * (Byte 18/19; die WAL-Einträge sind oben schon eingerechnet). Die Rohkopie auf dem Stick bleibt unverändert. */
    if (b[18] == 2) b[18] = 1;
    if (b[19] == 2) b[19] = 1;

    /* 3. integrity_check der Arbeitskopie */
    char g[300];
    sqlite3 *quelle = oeffne_speicher(b, bn, g, sizeof g);
    if (!quelle) return fehler(e, DB_FEHLER, g);
    if (!integritaet(quelle, g, sizeof g, &e->unbenutzt)) { sqlite3_close(quelle); return fehler(e, DB_FEHLER, g); }

    /* 4. Kopie über die SQLite-Backup-Schnittstelle, ebenfalls prüfen */
    sqlite3 *ziel = NULL;
    if (sqlite3_open_v2(":memory:", &ziel, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK) {
        snprintf(g, sizeof g, "SQLite: %s", ziel ? sqlite3_errmsg(ziel) : "kein Speicher"); sqlite3_close(ziel); sqlite3_close(quelle); return fehler(e, DB_FEHLER, g);
    }
    char ps_sql[64]; snprintf(ps_sql, sizeof ps_sql, "PRAGMA page_size=%u", seite);
    sqlite3_exec(ziel, ps_sql, NULL, NULL, NULL);
    sqlite3_backup *bk = sqlite3_backup_init(ziel, "main", quelle, "main");
    int rc = bk ? sqlite3_backup_step(bk, -1) : SQLITE_ERROR;
    int rc2 = bk ? sqlite3_backup_finish(bk) : SQLITE_ERROR;
    if (rc != SQLITE_DONE || rc2 != SQLITE_OK) {
        snprintf(g, sizeof g, "SQLite-Backup-Schnittstelle: %s", sqlite3_errmsg(ziel));
        sqlite3_close(ziel); sqlite3_close(quelle); return fehler(e, DB_FEHLER, g);
    }
    sqlite3_close(quelle);
    if (!integritaet(ziel, g, sizeof g, NULL)) { sqlite3_close(ziel); char g2[340]; snprintf(g2, sizeof g2, "Kopie: %s", g); return fehler(e, DB_FEHLER, g2); }
    sqlite3_int64 sz = 0;
    unsigned char *ser = sqlite3_serialize(ziel, "main", &sz, 0);
    sqlite3_close(ziel);
    if (!ser || sz <= 0) { sqlite3_free(ser); return fehler(e, DB_FEHLER, "Kopie ließ sich nicht aus SQLite holen"); }
    e->seiten = (unsigned long)((size_t)sz / seite);
    if (mit_bild) {
        e->bild = malloc((size_t)sz);
        if (!e->bild) { sqlite3_free(ser); return fehler(e, DB_FEHLER, "kein Arbeitsspeicher"); }
        memcpy(e->bild, ser, (size_t)sz); e->bild_n = (size_t)sz;
    }
    sqlite3_free(ser);
    e->ergebnis = DB_OK;
    return DB_OK;
}

void db_ergebnis_frei(db_ergebnis *e) { free(e->bild); e->bild = NULL; e->bild_n = 0; }

/* NEU 1.0.7 (da_Chris86 01.11.2026, Reste ohne Kachel): Kennung in app.db suchen - jede Tabelle mit einer Spalte "titleId"
 * (app.db der PS5 Pro FW 12.00: tbl_contentinfo, tbl_iconinfo_<Benutzer>, tbl_addon_<Benutzer>, tbl_playlist_<Benutzer>).
 * Ganz im Speicher auf einer Kopie der geprüften Bytes - keine Datei wird geöffnet.
 * NEU 2.1 (F-081, doku/SONY_DATENBANKEN.md): eine Zeile ist noch keine Kachel. 1 = installiert (Zeile in tbl_contentinfo, oder tbl_iconinfo sagt es:
 * installStatus nicht 0 oder dispLocation mit 0x80 = Startbildschirm), 2 = nur Bibliothek (gekauft oder gespielt, von Sony deinstalliert) oder nur in
 * einer Liste des Nutzers - daran gibt es nichts aufzuräumen. Fehlen die beiden Spalten (ältere Firmware), entscheidet allein tbl_contentinfo. */
static int bib_installiert(sqlite3 *db, const char *tab, const char *id)   /* 1 ja, 0 nein oder unbekannt, -1 Fehler */
{
    sqlite3_stmt *c = NULL; int da = 0, erg = 0;
    if (sqlite3_prepare_v2(db, "SELECT count(*) FROM pragma_table_info(?1) WHERE lower(name) IN ('installstatus','displocation')", -1, &c, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_text(c, 1, tab, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(c) == SQLITE_ROW) da = sqlite3_column_int(c, 0); else erg = -1;
    sqlite3_finalize(c);
    if (erg || da != 2) return erg;
    char *q = sqlite3_mprintf("SELECT 1 FROM \"%w\" WHERE titleId = ?1 AND (coalesce(installStatus, 0) <> 0 OR (coalesce(dispLocation, 0) & 128) <> 0) LIMIT 1", tab);
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(db, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return -1; }
    sqlite3_free(q);
    sqlite3_bind_text(s, 1, id, -1, SQLITE_TRANSIENT);
    int r = sqlite3_step(s);
    sqlite3_finalize(s);
    return r == SQLITE_ROW ? 1 : r == SQLITE_DONE ? 0 : -1;
}
int db_titel_suchen(const unsigned char *bild, size_t n, const char *id, char *grund, size_t gl)
{
    grund[0] = 0;
    if (!bild || !n || !id || !id[0]) { snprintf(grund, gl, "keine Daten"); return -1; }
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) { snprintf(grund, gl, "kein Speicher"); return -1; }
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, grund, gl);
    if (!db) return -1;
    sqlite3_stmt *t = NULL;
    int erg = 0, rt = SQLITE_DONE, tabellen = 0, titelliste = 0, nebenbei = 0;
    if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table'", -1, &t, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "Tabellen: %s", sqlite3_errmsg(db)); sqlite3_close(db); return -1;
    }
    while (erg == 0 && (rt = sqlite3_step(t)) == SQLITE_ROW) {
        const char *tab = (const char *)sqlite3_column_text(t, 0);
        if (!tab) continue;
        /* NEU 1.8 (#1585, PS5-Test 11.12.2026 22:35): tbl_addon_<Benutzer> sind Zusatzinhalt-Kaufdaten des Kontos - sie bleiben beim Austragen
         * absichtlich stehen (app/spielstand_db.c kz_fremdverweise) und sind keine Kachel. Mitgezählt meldete die Nachprüfung "steht noch
         * in app.db", obwohl die Kachel ausgetragen war, und der leere Ordner blieb stehen. */
        if (!sqlite3_strnicmp(tab, "tbl_addon_", 10)) continue;
        sqlite3_stmt *c = NULL; char *spalte = NULL; int rc;
        if (sqlite3_prepare_v2(db, "SELECT name FROM pragma_table_info(?1)", -1, &c, NULL) != SQLITE_OK) { snprintf(grund, gl, "Spalten: %s", sqlite3_errmsg(db)); erg = -1; break; }
        sqlite3_bind_text(c, 1, tab, -1, SQLITE_TRANSIENT);
        while ((rc = sqlite3_step(c)) == SQLITE_ROW) {
            const char *s = (const char *)sqlite3_column_text(c, 0);
            if (s && sqlite3_stricmp(s, "titleId") == 0) { spalte = sqlite3_mprintf("%s", s); break; }
        }
        sqlite3_finalize(c);
        if (!spalte && rc != SQLITE_DONE) { snprintf(grund, gl, "Spalten von %s: %s", tab, sqlite3_errmsg(db)); erg = -1; break; }
        if (!spalte) continue;
        tabellen++;
        int ci = !sqlite3_stricmp(tab, "tbl_contentinfo"); if (ci) titelliste = 1;
        char *q = sqlite3_mprintf("SELECT 1 FROM \"%w\" WHERE \"%w\" = ?1 LIMIT 1", tab, spalte);
        sqlite3_free(spalte);
        sqlite3_stmt *s = NULL;
        if (!q || sqlite3_prepare_v2(db, q, -1, &s, NULL) != SQLITE_OK) { snprintf(grund, gl, "Suche in %s: %s", tab, sqlite3_errmsg(db)); sqlite3_free(q); erg = -1; break; }
        sqlite3_free(q);
        sqlite3_bind_text(s, 1, id, -1, SQLITE_TRANSIENT);
        rc = sqlite3_step(s);
        if (rc == SQLITE_ROW) {   /* NEU 2.1 (F-081): installiert, oder nur Bibliothek/Liste */
            int in = ci ? 1 : !sqlite3_strnicmp(tab, "tbl_iconinfo_", 13) ? bib_installiert(db, tab, id) : 0;
            if (in == 1) erg = 1;
            else if (in < 0) { snprintf(grund, gl, "Suche in %s: %s", tab, sqlite3_errmsg(db)); erg = -1; }
            else nebenbei = 1;
        }
        else if (rc != SQLITE_DONE) { snprintf(grund, gl, "Suche in %s: %s", tab, sqlite3_errmsg(db)); erg = -1; }
        sqlite3_finalize(s);
    }
    /* Prüfung 01.11.2026: Lesefehler oder keine einzige Tabelle mit titleId (anderer Aufbau) -> unklar, nie "nicht in app.db" */
    if (erg == 0 && rt != SQLITE_DONE) { snprintf(grund, gl, "Tabellen: %s", sqlite3_errmsg(db)); erg = -1; }
    if (erg == 0 && tabellen == 0) { snprintf(grund, gl, "keine Tabelle mit titleId - Aufbau unbekannt"); erg = -1; }
    if (erg == 0 && nebenbei) { if (titelliste) erg = 2; else { snprintf(grund, gl, "tbl_contentinfo fehlt - Aufbau unbekannt"); erg = -1; } }
    sqlite3_finalize(t);
    sqlite3_close(db);
    return erg;
}

int db_appinfo_zeilen(const unsigned char *bild, size_t n, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                      void *ctx, char *grund, size_t gl)
{
    grund[0] = 0;
    if (!bild || !n || !zeile) { snprintf(grund, gl, "keine Daten"); return -1; }
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) { snprintf(grund, gl, "kein Speicher"); return -1; }
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, grund, gl);
    if (!db) return -1;
    sqlite3_stmt *s = NULL;
    if (sqlite3_prepare_v2(db, "SELECT titleId, key, CAST(val AS TEXT) FROM tbl_appinfo WHERE key = 'INSTALL_DIR_SAVEDATA' OR key GLOB 'SERVICE_ID_ADDCONT_ADD_[0-9]*'",
                           -1, &s, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "appinfo.db: %s", sqlite3_errmsg(db)); sqlite3_close(db); return -1;
    }
    int anz = 0, rc;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(s, 0), *f = (const char *)sqlite3_column_text(s, 1), *w = (const char *)sqlite3_column_text(s, 2);
        if (!t || !f) continue;
        zeile(ctx, t, f, w ? w : "");
        anz++;
    }
    if (rc != SQLITE_DONE) { snprintf(grund, gl, "appinfo.db: %s", sqlite3_errmsg(db)); anz = -1; }
    sqlite3_finalize(s);
    sqlite3_close(db);
    return anz;
}

/* NEU 1.0.8 (PS5-Test 07.11.2026): Sonys Spielstand-Liste savedata.db (Tabelle savedata) - je Spielstand Kennung und Titel. Nur lesen. */
int db_spielstand_zeilen(const unsigned char *bild, size_t n, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                         void *ctx, char *grund, size_t gl)
{
    grund[0] = 0;
    if (!bild || !n || !zeile) { snprintf(grund, gl, "keine Daten"); return -1; }
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) { snprintf(grund, gl, "kein Speicher"); return -1; }
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, grund, gl);
    if (!db) return -1;
    sqlite3_stmt *s = NULL;
    if (sqlite3_prepare_v2(db, "SELECT CAST(title_id AS TEXT), CAST(main_title AS TEXT), CAST(sub_title AS TEXT) FROM savedata", -1, &s, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "savedata.db: %s", sqlite3_errmsg(db)); sqlite3_close(db); return -1;
    }
    int anz = 0, rc;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(s, 0), *h = (const char *)sqlite3_column_text(s, 1), *u = (const char *)sqlite3_column_text(s, 2);
        if (!t || !h || !h[0]) continue;
        /* Titel gleich Untertitel (L.A. Noire: zweimal "Benutzereinstellungen & Freischaltobjekte"): der Spielstand beschreibt nur sich selbst */
        if (u && !strcmp(h, u)) continue;
        zeile(ctx, t, "SPIELSTAND_TITEL", h);
        anz++;
    }
    if (rc != SQLITE_DONE) { snprintf(grund, gl, "savedata.db: %s", sqlite3_errmsg(db)); anz = -1; }
    sqlite3_finalize(s);
    sqlite3_close(db);
    return anz;
}

/* NEU 1.0.10 (da_Chris86 10.11.2026: Datenbank-Übersicht im Protokoll, nur lesen): je Zeile von tbl_contentinfo in app.db eine Meldung
 * (Kennung, "APPDB", Wert). Wert: "u=<uninstallable>;l=<contentLocation>;t=<appType>;h=<hddLocation>;x=<externalHddAppStatus>;
 * g=<Anzahl anderer Titel mit demselben localConceptId>;c=<localConceptId>;s=<contentStatus>;n=<titleName>" - der Name steht zuletzt (darf ';' enthalten).
 * NEU 2.0 (Test .102 FW 14.23, 24.12.2026): s = contentStatus - 0 bei allen installierten Titeln (12.00/13.60/14.23 geprüft), 1 bei einer laufenden
 * Installation (GTA VI, Download-Auftrag in bgft.db offen) - kern_appdb_installation_laeuft.
 * Fehlt eine Spalte (andere Firmware), steht dort "?". Ganz im Speicher, nur lesen. Anzahl Zeilen, -1 = Fehler (grund).
 * NEU 2.1 (F-081): danach je Titel, den ein Konto kennt (tbl_iconinfo_<Konto>, auch gekaufte und längst deinstallierte), eine Meldung
 * (Kennung, "BIBLIOTHEK", "i=<1 installiert, 0 nur Bibliothek, ? unbekannt>;n=<Name>"), über alle Konten zusammengefasst - ohne Konto und ohne Kaufdaten.
 * Sie zählen nicht mit; ist die Bibliothek nicht lesbar, fehlen sie einfach. */
static void bib_zeilen(sqlite3 *db, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert), void *ctx)
{
    static const char *const SP[5] = { "titleId", "titleName", "utmTitleName", "installStatus", "dispLocation" };
    char *q = NULL; sqlite3_stmt *t = NULL;
    if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table' AND lower(substr(name, 1, 13)) = 'tbl_iconinfo_' ORDER BY name", -1, &t, NULL) != SQLITE_OK) return;
    while (sqlite3_step(t) == SQLITE_ROW) {
        const char *tab = (const char *)sqlite3_column_text(t, 0); sqlite3_stmt *c = NULL; int da[5] = { 0 };
        if (!tab || sqlite3_prepare_v2(db, "SELECT name FROM pragma_table_info(?1)", -1, &c, NULL) != SQLITE_OK) continue;
        sqlite3_bind_text(c, 1, tab, -1, SQLITE_TRANSIENT);
        while (sqlite3_step(c) == SQLITE_ROW) { const char *s = (const char *)sqlite3_column_text(c, 0); for (int i = 0; s && i < 5; i++) if (!sqlite3_stricmp(s, SP[i])) da[i] = 1; }
        sqlite3_finalize(c);
        if (!da[0]) continue;
        char *n = sqlite3_mprintf("%s%sSELECT CAST(titleId AS TEXT) AS t, %s AS i, coalesce(nullif(%s, ''), %s, '') AS n FROM \"%w\"", q ? q : "", q ? " UNION ALL " : "",
            da[3] && da[4] ? "(CASE WHEN coalesce(installStatus, 0) <> 0 OR (coalesce(dispLocation, 0) & 128) <> 0 THEN 2 ELSE 0 END)" : "1",
            da[1] ? "trim(CAST(titleName AS TEXT))" : "''", da[2] ? "trim(CAST(utmTitleName AS TEXT))" : "NULL", tab);
        sqlite3_free(q); q = n; if (!q) break;
    }
    sqlite3_finalize(t);
    char *g = q ? sqlite3_mprintf("SELECT t, max(i), max(n) FROM (%s) WHERE t IS NOT NULL GROUP BY t ORDER BY t", q) : NULL;
    sqlite3_free(q);
    sqlite3_stmt *s = NULL;
    if (g && sqlite3_prepare_v2(db, g, -1, &s, NULL) == SQLITE_OK)
        while (sqlite3_step(s) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(s, 0), *n = (const char *)sqlite3_column_text(s, 2); int i = sqlite3_column_int(s, 1);
            char *w = id && id[0] ? sqlite3_mprintf("i=%s;n=%s", i == 2 ? "1" : i ? "?" : "0", n ? n : "") : NULL;
            if (w) zeile(ctx, id, "BIBLIOTHEK", w);
            sqlite3_free(w);
        }
    sqlite3_finalize(s); sqlite3_free(g);
}
int db_appdb_zeilen(const unsigned char *bild, size_t n, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                    void *ctx, char *grund, size_t gl)
{
    grund[0] = 0;
    if (!bild || !n || !zeile) { snprintf(grund, gl, "keine Daten"); return -1; }
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) { snprintf(grund, gl, "kein Speicher"); return -1; }
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, grund, gl);
    if (!db) return -1;
    static const char *const SP[8] = { "titleName", "uninstallable", "contentLocation", "appType", "hddLocation", "externalHddAppStatus", "localConceptId", "contentStatus" };
    int da[8] = { 0 }, titel_da = 0, rc;
    sqlite3_stmt *c = NULL;
    if (sqlite3_prepare_v2(db, "SELECT name FROM pragma_table_info('tbl_contentinfo')", -1, &c, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "app.db: %s", sqlite3_errmsg(db)); sqlite3_close(db); return -1;
    }
    while ((rc = sqlite3_step(c)) == SQLITE_ROW) {
        const char *s = (const char *)sqlite3_column_text(c, 0);
        if (!s) continue;
        if (!sqlite3_stricmp(s, "titleId")) titel_da = 1;
        for (int i = 0; i < 8; i++) if (!sqlite3_stricmp(s, SP[i])) da[i] = 1;
    }
    sqlite3_finalize(c);
    if (rc != SQLITE_DONE || !titel_da) { snprintf(grund, gl, "app.db: tbl_contentinfo ohne titleId - Aufbau unbekannt"); sqlite3_close(db); return -1; }
    char *q = sqlite3_mprintf("SELECT CAST(t.titleId AS TEXT), %s, %s, %s, %s, %s, %s, %s, %s, %s FROM tbl_contentinfo t",
        da[0] ? "CAST(t.titleName AS TEXT)" : "NULL", da[1] ? "CAST(t.uninstallable AS TEXT)" : "NULL", da[2] ? "CAST(t.contentLocation AS TEXT)" : "NULL",
        da[3] ? "CAST(t.appType AS TEXT)" : "NULL", da[4] ? "CAST(t.hddLocation AS TEXT)" : "NULL", da[5] ? "CAST(t.externalHddAppStatus AS TEXT)" : "NULL",
        da[6] ? "CAST(t.localConceptId AS TEXT)" : "NULL",
        da[6] ? "(SELECT count(*) FROM tbl_contentinfo o WHERE o.localConceptId = t.localConceptId AND o.titleId <> t.titleId)" : "NULL",
        da[7] ? "CAST(t.contentStatus AS TEXT)" : "NULL");
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(db, q, -1, &s, NULL) != SQLITE_OK) { snprintf(grund, gl, "app.db: %s", sqlite3_errmsg(db)); sqlite3_free(q); sqlite3_close(db); return -1; }
    sqlite3_free(q);
    int anz = 0;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(s, 0);
        if (!t || !t[0]) continue;
        const char *v[10];
        for (int i = 1; i <= 9; i++) { v[i] = (const char *)sqlite3_column_text(s, i); }
        char *w = sqlite3_mprintf("u=%s;l=%s;t=%s;h=%s;x=%s;g=%s;c=%s;s=%s;n=%s", v[2] ? v[2] : "?", v[3] ? v[3] : "?", v[4] ? v[4] : "?", v[5] ? v[5] : "?",
                                  v[6] ? v[6] : "?", v[8] ? v[8] : "?", v[7] ? v[7] : "", v[9] ? v[9] : "?", v[1] ? v[1] : "");
        if (!w) { snprintf(grund, gl, "kein Speicher"); anz = -1; break; }
        zeile(ctx, t, "APPDB", w);
        sqlite3_free(w);
        anz++;
    }
    if (anz >= 0 && rc != SQLITE_DONE) { snprintf(grund, gl, "app.db: %s", sqlite3_errmsg(db)); anz = -1; }
    sqlite3_finalize(s);
    if (anz >= 0) bib_zeilen(db, zeile, ctx);
    sqlite3_close(db);
    return anz;
}

/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40, Zusatzinhalte): Sonys Liste der installierten Zusatzinhalte (addcont.db, Tabelle addcont:
 * title_id, dir_name, content_id - auf da_Chris86s PS5 12.11.2026 22:49 so gelesen). Je Zeile (Kennung, "ZUSATZ", "<dir_name>\t<content_id>"). */
int db_addcont_zeilen(const unsigned char *bild, size_t n, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                      void *ctx, char *grund, size_t gl)
{
    grund[0] = 0;
    if (!bild || !n || !zeile) { snprintf(grund, gl, "keine Daten"); return -1; }
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) { snprintf(grund, gl, "kein Speicher"); return -1; }
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, grund, gl);
    if (!db) return -1;
    sqlite3_stmt *s = NULL;
    if (sqlite3_prepare_v2(db, "SELECT CAST(title_id AS TEXT), CAST(dir_name AS TEXT), CAST(content_id AS TEXT) FROM addcont", -1, &s, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "addcont.db: %s", sqlite3_errmsg(db)); sqlite3_close(db); return -1;
    }
    int anz = 0, rc;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(s, 0), *d = (const char *)sqlite3_column_text(s, 1), *c = (const char *)sqlite3_column_text(s, 2);
        if (!t || !t[0]) continue;
        char *w = sqlite3_mprintf("%s\t%s", d ? d : "", c ? c : "");
        if (!w) { snprintf(grund, gl, "kein Speicher"); anz = -1; break; }
        zeile(ctx, t, "ZUSATZ", w);
        sqlite3_free(w);
        anz++;
    }
    if (anz >= 0 && rc != SQLITE_DONE) { snprintf(grund, gl, "addcont.db: %s", sqlite3_errmsg(db)); anz = -1; }
    sqlite3_finalize(s);
    sqlite3_close(db);
    return anz;
}

/* NEU 2.0 (B5/B10, Original-.24 FW 14.42 vom 24.12.2026: av_content.db, Tabelle tbl_PhotoVideo - content_path, duration_ms, size,
 * account1..account20 = Position aus tbl_Account (account_id = Konto, wie /user/home/<8 Hex>); tbl_ExtraData type 1 = Aufnahme an einer
 * Trophäe, 1.742 von 1.775 Zeilen). Je Aufnahme (content_path, "AUFNAHME", "d=<ms>;s=<Byte>;k=<Konto>;t=<0|1>"). Fehlen Spalten (ältere
 * Firmware), nur der Pfad ("d=0;s=0;k=;t="). Nur lesen. */
int db_aufnahmen_zeilen(const unsigned char *bild, size_t n, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                        void *ctx, char *grund, size_t gl)
{
    grund[0] = 0;
    if (!bild || !n || !zeile) { snprintf(grund, gl, "keine Daten"); return -1; }
    unsigned char *b = sqlite3_malloc64(n);
    if (!b) { snprintf(grund, gl, "kein Speicher"); return -1; }
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, grund, gl);
    if (!db) return -1;
    unsigned konto[21]; memset(konto, 0, sizeof konto);
    sqlite3_stmt *s = NULL;
    if (sqlite3_prepare_v2(db, "SELECT account_id, position_of_account FROM tbl_Account", -1, &s, NULL) == SQLITE_OK) {
        while (sqlite3_step(s) == SQLITE_ROW) {
            long long id = sqlite3_column_int64(s, 0); int pos = sqlite3_column_int(s, 1);
            if (pos >= 1 && pos <= 20 && id > 0 && id <= 0xFFFFFFFFLL) konto[pos] = (unsigned)id;
        }
        sqlite3_finalize(s); s = NULL;
    }
    static const char *const VOLL =
        "SELECT CAST(content_path AS TEXT), duration_ms, size, account1, account2, account3, account4, account5, account6, account7, account8,"
        " account9, account10, account11, account12, account13, account14, account15, account16, account17, account18, account19, account20,"
        " (SELECT COUNT(*) FROM tbl_ExtraData x WHERE x.mrid = p.mrid AND x.type = 1) FROM tbl_PhotoVideo p";
    int voll = sqlite3_prepare_v2(db, VOLL, -1, &s, NULL) == SQLITE_OK;
    if (!voll && sqlite3_prepare_v2(db, "SELECT CAST(content_path AS TEXT) FROM tbl_PhotoVideo", -1, &s, NULL) != SQLITE_OK) {
        snprintf(grund, gl, "av_content.db: %s", sqlite3_errmsg(db)); sqlite3_close(db); return -1;
    }
    int anz = 0, rc;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
        const char *p = (const char *)sqlite3_column_text(s, 0);
        if (!p || strncmp(p, "/av_contents/", 13) != 0) continue;
        char w[160];
        if (voll) {
            unsigned k = 0; int kn = 0;
            for (int i = 1; i <= 20; i++) if (sqlite3_column_int64(s, 2 + i) != 0 && konto[i]) { k = konto[i]; kn++; }
            char ks[12] = ""; if (kn == 1) snprintf(ks, sizeof ks, "%08x", k);   /* nur ein Konto ist eindeutig */
            snprintf(w, sizeof w, "d=%lld;s=%lld;k=%s;t=%d", (long long)sqlite3_column_int64(s, 1), (long long)sqlite3_column_int64(s, 2), ks,
                     sqlite3_column_int(s, 23) > 0 ? 1 : 0);
        } else snprintf(w, sizeof w, "d=0;s=0;k=;t=");
        zeile(ctx, p, "AUFNAHME", w);
        anz++;
    }
    if (anz >= 0 && rc != SQLITE_DONE) { snprintf(grund, gl, "av_content.db: %s", sqlite3_errmsg(db)); anz = -1; }
    sqlite3_finalize(s);
    sqlite3_close(db);
    return anz;
}

/* NEU 2.1 (Frühwarnung, da_Chris86 31.12.2026 20:24 und 1.1.2027 10:06: "dass wir nicht diese Fehler erst sehen, wenn sie passieren"): bei jedem Nachschauen prüfen, ob
 * Sonys Listen noch so aufgebaut sind, wie PS5 Cleanup sie beim Löschen, Sichern und Zurückholen ändert - auch wenn der Nutzer gar nichts löscht. Fehlt eine Spalte, kommt ein
 * neuer Auslöser dazu (ein Tool oder eine neue Firmware) oder nennt eine unbekannte Tabelle Spiele, steht das im Protokoll, bevor jemand daran scheitert. Nur lesen, auf der
 * Kopie im Speicher. Nie Namen, Konten oder Spiele: Ziffernfolgen ab 6 Stellen (Kontonummern im Tabellennamen) werden zu #. */
void (*db_vorpruefung_melden)(const char *datei, const char *aufbau, const char *abweichung) = NULL;
int db_vorpruefung_englisch = 0;
static const struct { const char *datei, *tab, *sp; } VP[] = {   /* was Cleanup ändert oder zum Ändern braucht; "*" = Tabelle je Konto, darf fehlen */
    { "app.db", "tbl_contentinfo", "titleId,localConceptId,contentLocation" }, { "app.db", "tbl_conceptmetadata", "localConceptId" },
    { "app.db", "tbl_iconinfo_*", "titleId" }, { "app.db", "tbl_concepticoninfo_*", "primaryTitleId,localConceptId" }, { "app.db", "tbl_group_*", "itemId" }, { "app.db", "tbl_info_*", "key,value" },
    { "app.db", "tbl_playlist_*", "titleId" }, { "app.db", "tbl_addon_*", "titleId,entitlementId" },
    { "appinfo.db", "tbl_appinfo", "titleId,key,val" }, { "appinfo.db", "tbl_conceptinfo", "local_concept_id,key,val" },
    { "savedata.db", "savedata", "title_id" },
    { "av_content.db", "tbl_PhotoVideo", "mrid,content_path,account1" }, { "av_content.db", "tbl_ExtraData", "mrid,type" }, { "av_content.db", "tbl_Account", "account_id,position_of_account" },
    { "av_content.db", "tbl_UpdateSquence", "sequence" },
    { "addcont.db", "addcont", "title_id,dir_name,content_id" }, { NULL, NULL, NULL } };
static int vp_passt(const char *muster, const char *t) { size_t l = strlen(muster); return muster[l - 1] == '*' ? !strncmp(muster, t, l - 1) : !strcmp(muster, t); }
static void vp_ohne_zahl(const char *t, char *aus, size_t n)   /* Ziffernfolgen ab 6 Stellen und Leerraum weg */
{
    size_t l = 0;
    for (const char *p = t ? t : ""; *p && l + 1 < n; ) {
        size_t z = strspn(p, "0123456789");
        if (z >= 6) { aus[l++] = '#'; p += z; } else if (z) { while (z-- && l + 1 < n) aus[l++] = *p++; } else { if (*p != ' ' && *p != '\n' && *p != '\r' && *p != '\t' && *p != '"') aus[l++] = *p; p++; }
    }
    aus[l] = 0;
}
static void vp_dazu(char *ab, size_t an, const char *fmt, const char *x, const char *y)
{ size_t l = strlen(ab); if (l + 1 < an) { if (l) l += (size_t)snprintf(ab + l, an - l, "; "); if (l + 1 < an) snprintf(ab + l, an - l, fmt, x, y); } }
void db_vorpruefung(const unsigned char *bild, size_t n, const char *datei, int unbenutzt)
{
    if (!db_vorpruefung_melden || !bild || !n) return;
    const int en = db_vorpruefung_englisch; char gr[200] = "", ab[700] = "", auf[16]; unsigned h = 2166136261u;
    unsigned char *b = sqlite3_malloc64(n); if (!b) return;
    memcpy(b, bild, n);
    sqlite3 *db = oeffne_speicher(b, n, gr, sizeof gr); if (!db) return;
    if (unbenutzt > 0) { char z[16]; snprintf(z, sizeof z, "%d", unbenutzt); vp_dazu(ab, sizeof ab, en ? "%s unused pages%s" : "%s unbenutzte Seiten%s", z, ""); }
    sqlite3_stmt *s = NULL; enum { NL = 8000 }; char *norm = calloc(2, NL), *vor = norm ? norm + NL : NULL; if (!norm) { sqlite3_close(db); return; } int da[sizeof VP / sizeof VP[0]] = { 0 };
    if (sqlite3_prepare_v2(db, "SELECT name, sql FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%' ORDER BY name", -1, &s, NULL) != SQLITE_OK) { free(norm); sqlite3_close(db); return; }
    while (sqlite3_step(s) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(s, 0), *q = (const char *)sqlite3_column_text(s, 1); char tn[80]; if (!t) continue;
        vp_ohne_zahl(t, tn, sizeof tn); vp_ohne_zahl(q, norm, NL);
        if (strcmp(norm, vor)) { for (const char *p = norm; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u; memcpy(vor, norm, NL); }   /* mehrere Konten: dieselbe Tabelle zählt einmal */
        int bekannt = 0;
        for (int i = 0; VP[i].datei; i++) {
            if (strcmp(VP[i].datei, datei) || !vp_passt(VP[i].tab, t)) continue;
            bekannt = 1; const int erst = !da[i]; da[i] = 1;
            char sp[120]; snprintf(sp, sizeof sp, "%s", VP[i].sp);
            for (char *r = NULL, *x = strtok_r(sp, ",", &r); x; x = strtok_r(NULL, ",", &r)) {
                char *w = sqlite3_mprintf("SELECT count(*) FROM pragma_table_info(%Q) WHERE name = %Q", t, x); sqlite3_stmt *c = NULL; int z = 1;
                if (w && sqlite3_prepare_v2(db, w, -1, &c, NULL) == SQLITE_OK && sqlite3_step(c) == SQLITE_ROW) z = sqlite3_column_int(c, 0);
                sqlite3_finalize(c); sqlite3_free(w);
                if (!z && erst) vp_dazu(ab, sizeof ab, en ? "column missing: %s.%s" : "Spalte fehlt: %s.%s", tn, x);
            }
        }
        if (!bekannt && !strcmp(datei, "app.db") && strcmp(t, "tbl_version")) {   /* nennt eine Tabelle, die Cleanup nicht kennt, Spiele? (F-104: so eine Stelle blockierte bis 2.0) */
            char *w = NULL; sqlite3_stmt *c = NULL;
            w = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q)", t); char *bed = NULL;
            if (w && sqlite3_prepare_v2(db, w, -1, &c, NULL) == SQLITE_OK) while (sqlite3_step(c) == SQLITE_ROW) {
                const char *x = (const char *)sqlite3_column_text(c, 0); if (!x) continue;
                char *m = sqlite3_mprintf("%s%sCAST(\"%w\" AS TEXT) GLOB '*[A-Z][A-Z][A-Z][A-Z][0-9][0-9][0-9][0-9][0-9]*'", bed ? bed : "", bed ? " OR " : "", x); sqlite3_free(bed); bed = m; if (!bed) break; }
            sqlite3_finalize(c); c = NULL; sqlite3_free(w);
            w = bed ? sqlite3_mprintf("SELECT count(*) FROM \"%w\" WHERE %s", t, bed) : NULL; int z = 0;
            if (w && sqlite3_prepare_v2(db, w, -1, &c, NULL) == SQLITE_OK && sqlite3_step(c) == SQLITE_ROW) z = sqlite3_column_int(c, 0);
            sqlite3_finalize(c); sqlite3_free(w); sqlite3_free(bed);
            if (z > 0) vp_dazu(ab, sizeof ab, en ? "unknown table mentions titles: %s%s" : "unbekannte Tabelle nennt Titel: %s%s", tn, "");
        }
    }
    sqlite3_finalize(s); s = NULL;
    for (int i = 0; VP[i].datei; i++) if (!strcmp(VP[i].datei, datei) && !da[i] && VP[i].tab[strlen(VP[i].tab) - 1] != '*') vp_dazu(ab, sizeof ab, en ? "table missing: %s%s" : "Tabelle fehlt: %s%s", VP[i].tab, "");
    if (sqlite3_prepare_v2(db, "SELECT name, tbl_name FROM sqlite_master WHERE type = 'trigger' ORDER BY name", -1, &s, NULL) == SQLITE_OK) while (sqlite3_step(s) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(s, 0), *u = (const char *)sqlite3_column_text(s, 1); if (!t || !u) continue;
        if (!strncmp(t, "trggr_", 6) || !strncmp(t, "trig_insert_drm_", 16) || !strncmp(t, "trig_update_drm_", 16)) continue;   /* Sonys eigene (Aufnahmen) und die von kstuff - bekannt, in Ordnung */
        char tn[80], un[80]; vp_ohne_zahl(t, tn, sizeof tn); vp_ohne_zahl(u, un, sizeof un);
        vp_dazu(ab, sizeof ab, en ? "unknown trigger %s on %s" : "unbekannter Auslöser %s auf %s", tn, un);
    }
    sqlite3_finalize(s); sqlite3_close(db); free(norm);
    snprintf(auf, sizeof auf, "%08x", h);
    db_vorpruefung_melden(datei, auf, ab);
}
