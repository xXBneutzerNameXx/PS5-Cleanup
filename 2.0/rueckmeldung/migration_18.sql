-- NEU 1.8: Tabelle für das Live-Kästchen (GET /karte). Nur eine neue Tabelle, an den Rückmeldungen ändert sich nichts.
-- Einspielen VOR dem Hochladen des neuen Workers:  npx wrangler d1 execute ps5cleanup-feedback --remote --file=migration_18.sql
CREATE TABLE IF NOT EXISTS karte (
  id      INTEGER PRIMARY KEY,
  art     TEXT    NOT NULL CHECK (art IN ('update', 'eigen', 'hinweis')),
  version TEXT,
  ab      TEXT,
  bis     TEXT,
  sprache TEXT    NOT NULL,
  titel   TEXT,
  punkte  TEXT,
  text    TEXT,
  aktiv   INTEGER NOT NULL DEFAULT 1
);
-- NEU 1.8 (13.12.2026): Zahlen für die Live-Zeile des Kästchens (eine Zeile; der Worker legt die Tabelle bei Bedarf selbst an - zahlenAktualisieren)
CREATE TABLE IF NOT EXISTS zahlen (id INTEGER PRIMARY KEY CHECK (id = 1), stand TEXT NOT NULL, eintraege INTEGER NOT NULL, downloads INTEGER);
