-- NEU 1.4 (23.11.2026): bt - womit PS5 Cleanup bedient wurde (a App mit eigener Kachel, e ELF-Oberfläche wie 1.3, w nur Browser)
-- Einspielen VOR dem Hochladen des neuen Workers:  npx wrangler d1 execute ps5cleanup-feedback --remote --file=migration_14.sql
ALTER TABLE meldungen ADD COLUMN bt TEXT CHECK (bt IS NULL OR bt IN ('a', 'e', 'w'));
