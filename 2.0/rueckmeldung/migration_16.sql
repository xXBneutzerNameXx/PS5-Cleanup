-- NEU 26.11.2026 (da_Chris86: "#233 kam nicht" - Tageslimit der Benachrichtigungen): 👍 über dem Limit werden gesammelt und stündlich
-- als eine Meldung geschickt. Nur eine neue Tabelle, an den Rückmeldungen ändert sich nichts.
-- Einspielen VOR dem Hochladen des neuen Workers:  npx wrangler d1 execute ps5cleanup-feedback --remote --file=migration_16.sql
CREATE TABLE IF NOT EXISTS ha_sammel (
  id     INTEGER PRIMARY KEY CHECK (id = 1),
  anzahl INTEGER NOT NULL,
  seit   TEXT    NOT NULL
);
