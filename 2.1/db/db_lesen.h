/* PS5 Cleanup - Spieldatenbanken (app.db, appinfo.db) nur lesen und prüfen - siehe db_lesen.c
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 */
#ifndef DB_LESEN_H
#define DB_LESEN_H
#include "../kern/kern.h"

/* quelle: Ordner mit den Datenbanken (PS5: /system_data/priv/mms). Nur lesen: app.db und appinfo.db samt -wal/-journal je
 * zweimal gleich gelesen und mit SQLite im Speicher geprüft (integrity_check, Kopie über die Backup-Schnittstelle).
 * Es wird nichts geschrieben. true = beide ok. *bericht: Zeilen fürs Protokoll (bei false am Ende
 * "Datenbank-Prüfung FEHLGESCHLAGEN: <Grund>"). */
bool db_beide_pruefen(arena *a, const char *quelle, const char **bericht);
/* NEU 1.0.7 (da_Chris86 01.11.2026, Reste ohne Kachel): steht die Kennung id in app.db (quelle = Ordner mit app.db)? Nur lesen:
 * app.db samt -wal/-journal zweimal gleich gelesen, mit SQLite im Speicher geprüft, dann gesucht (db_titel_suchen).
 * 1 = ja (installiert), 0 = nein, -1 = nicht prüfbar (*grund). NEU 2.1 (F-081): 2 = nur in der Bibliothek (gekauft oder gespielt, von Sony
 * deinstalliert) oder in einer Liste des Nutzers - keine Kachel, der Eintrag bleibt unangetastet. */
int db_kennung_in_appdb(arena *a, const char *quelle, const char *id, const char **grund);
/* nur für Tests (Codex-Prüfung 330): wird zwischen dem Lesen der Begleitdateien und dem Nachlesen der Hauptdatei aufgerufen */
extern void (*db_test_zwischen)(const char *pfad);
/* NEU 1.0.7 (PS5-Test 02.11.2026): appinfo.db (quelle = Ordner) samt -wal/-journal NUR LESEN, im Speicher prüfen und jede Zeile
 * INSTALL_DIR_SAVEDATA / SERVICE_ID_ADDCONT_ADD_<n> melden (db_appinfo_zeilen). Ein Versuch - die Suche soll nicht warten.
 * Anzahl Zeilen, -1 = nicht lesbar (*grund). */
int db_appinfo_angaben(arena *a, const char *quelle, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                       void *ctx, const char **grund);
/* NEU 1.0.8 (PS5-Test 07.11.2026): Sonys Spielstand-Liste (datei = Pfad der savedata.db, PS5: /system_data/savedata/<Benutzer>/db/user/
 * savedata.db) samt -wal/-journal NUR LESEN, im Speicher prüfen und je Spielstand (Kennung, "SPIELSTAND_TITEL", Titel) melden
 * (db_spielstand_zeilen). Ein Versuch. Anzahl Zeilen, -1 = nicht lesbar (*grund). */
int db_spielstand_angaben(arena *a, const char *datei, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                          void *ctx, const char **grund);
/* F-053 (30.12.2026): dieselbe Liste für alle Benutzer - PS4-Spielstände (/system_data/savedata) UND PS5-Spielstände (/system_data/savedata_prospero;
 * die fehlten bis dahin, ein PS5-Spielstand ohne Aufnahmen hieß nur nach seiner Kennung oder nach einem verknüpften Spiel). wurzel = "" auf der PS5;
 * melde (darf NULL sein) bekommt je Datei Pfad, Anzahl und Grund. Anzahl gelesener Dateien. */
int db_spielstand_alle(arena *a, const char *wurzel, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert), void *ctx,
                       void (*melde)(void *mctx, const char *pfad, int anzahl, const char *grund), void *mctx);
/* NEU 1.0.10 (da_Chris86 10.11.2026, Datenbank-Übersicht im Protokoll): app.db (quelle = Ordner) samt -wal/-journal NUR LESEN, im Speicher
 * prüfen und je Titel eine Zeile (Kennung, "APPDB", Wert) melden, danach die Bibliothek ("BIBLIOTHEK", NEU 2.1) (db_appdb_zeilen). Ein Versuch. Anzahl Titel, -1 = nicht lesbar (*grund). */
int db_appdb_titel(arena *a, const char *quelle, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                   void *ctx, const char **grund);
/* NEU 1.0.10 (12.11.2026 22:40): Sonys Zusatzinhalt-Liste addcont.db (quelle = Ordner) genauso NUR LESEN und prüfen, je Zusatzinhalt
 * (Kennung, "ZUSATZ", "<dir_name>\t<content_id>") melden (db_addcont_zeilen). Ein Versuch. Anzahl, -1 = nicht lesbar (*grund). */
int db_addcont_angaben(arena *a, const char *quelle, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                       void *ctx, const char **grund);
/* NEU 2.0 (B5/B10): Sonys Aufnahmen-Liste av_content.db (quelle = Ordner) genauso nur lesen und pruefen (db_aufnahmen_zeilen). */
int db_aufnahmen_angaben(arena *a, const char *quelle, void (*zeile)(void *ctx, const char *titel, const char *feld, const char *wert),
                         void *ctx, const char **grund);

#endif
