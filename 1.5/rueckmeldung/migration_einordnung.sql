-- 29.11.2026 (da_Chris86: 'solche Ergebnisse verfälschen ja unseren Wert'): Einordnung einer Rückmeldung durch den Entwickler.
-- 'kein_fehler' = 👎 ohne Programmfehler (Nutzer hat selbst so gewählt) - zählt nicht bei Kompatibilität/Firmware. Erste: #360.
-- Auf der echten Datenbank ausgeführt am 29.11.2026; die Übersicht berücksichtigt es erst nach dem nächsten Deploy des Rückmelde-Workers.
ALTER TABLE meldungen ADD COLUMN einordnung TEXT;
