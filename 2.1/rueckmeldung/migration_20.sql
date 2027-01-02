-- F-080 (31.12.2026): lange Protokolle - der Teil hinter 120.000 Zeichen kommt in eine zweite Spalte. Nur eine neue, leere Spalte, an den Rückmeldungen ändert sich nichts.
-- Einspielen VOR dem Hochladen des neuen Workers:  npx wrangler d1 execute ps5cleanup-feedback --remote --file=migration_20.sql
ALTER TABLE meldungen ADD COLUMN protokoll2 TEXT CHECK (protokoll2 IS NULL OR length(protokoll2) <= 300000);
