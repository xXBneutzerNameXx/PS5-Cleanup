-- Zurückschalten nach der Tester-Suche (siehe karte_arabisch_tester.sql): Tester-Hinweis aus, die drei englischen Dankes-Hinweise wieder an.
UPDATE karte SET aktiv = 0 WHERE art = 'hinweis' AND sprache = 'en' AND text LIKE 'Speak Arabic?%';
UPDATE karte SET aktiv = 1 WHERE id IN (4, 15, 16) AND art = 'hinweis' AND sprache = 'en';
