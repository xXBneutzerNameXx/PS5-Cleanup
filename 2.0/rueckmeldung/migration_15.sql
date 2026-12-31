-- NEU 23.11.2026 (da_Chris86: "mehr Sprachen"): gl = Sprache des Geräts, auf dem die Rückmeldeseite geöffnet wird (aus dem Browser,
-- nur das Sprachkürzel ohne Land, z. B. fr), sl = Systemsprache der PS5 (schickt die App ab 1.4). Zeigt, in welche Sprachen übersetzt werden sollte.
-- Einspielen VOR dem Hochladen des neuen Workers:  npx wrangler d1 execute ps5cleanup-feedback --remote --file=migration_15.sql
ALTER TABLE meldungen ADD COLUMN gl TEXT CHECK (gl IS NULL OR length(gl) BETWEEN 2 AND 8);
ALTER TABLE meldungen ADD COLUMN sl TEXT CHECK (sl IS NULL OR length(sl) BETWEEN 2 AND 8);
