-- NEU 13.12.2026 (da_Chris86 18:01-18:06: über das Live-Kästchen arabischsprachige Tester suchen, "die sollen sich auf GitHub melden",
-- täglich zeigen, bis 2-3 Tester da sind; Diskussion #8 angelegt 13.12.2026, "dann schalten wir wieder um"). Gezielt nur an arabische PS5s geht mit 1.8 nicht (die App
-- schickt nur ihre Anzeigesprache; arabische PS5s zeigen Englisch) - darum für alle englischen Nutzer. Die drei englischen Dankes-
-- Hinweise (id 4, 15, 16) werden nur ausgeschaltet, nicht gelöscht.
-- Text kurz gehalten: am Fernseher und im Browser stehen höchstens zwei Zeilen (Vorschau 13.12.2026 18:16 geprüft; die lange
-- Fassung mit Link auf discussions/8 wurde nach der zweiten Zeile abgeschnitten, der Link fehlte).
-- Zurückschalten: karte_arabisch_tester_aus.sql
UPDATE karte SET aktiv = 0 WHERE id IN (4, 15, 16) AND art = 'hinweis' AND sprache = 'en';
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'en', 'Speak Arabic? Help check the translation: github.com/xXBneutzerNameXx/PS5-Cleanup', 1);
