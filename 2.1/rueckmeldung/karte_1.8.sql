-- 13.12.2026 Claude: Live-Kästchen 1.8 - erst zum Release 1.8 ausführen (da_Chris86 OK; Inhalt am 13.12.2026 von ihm bestätigt):
--   npx wrangler d1 execute ps5cleanup-feedback --remote --file karte_1.8.sql
-- Oben "Neu in 1.8" mit 3 Punkten (mehr passen auf Deutsch nicht ins Kästchen). Unten die goldene Live-Zeile (art hinweis, ab 1.8) - jederzeit änderbar ohne neue Version.
DELETE FROM karte WHERE id > 4;
UPDATE karte SET art = 'eigen', version = '1.8', ab = NULL, bis = NULL, titel = 'Neu in 1.8', punkte = '["Laufendes wird vorher geschlossen", "Daten stehen beim richtigen Spiel", "Hängende Reste blockieren nicht mehr"]', text = NULL, aktiv = 1 WHERE id = 1;
UPDATE karte SET art = 'hinweis', version = NULL, ab = '1.8', bis = NULL, titel = NULL, punkte = NULL, text = 'Danke für eure Hilfe – 1.9 ist in Arbeit.', aktiv = 1 WHERE id = 3;
UPDATE karte SET art = 'eigen', version = '1.8', ab = NULL, bis = NULL, titel = 'New in 1.8', punkte = '["Running apps are closed first", "Data shows up with the right game", "Stuck leftovers no longer block"]', text = NULL, aktiv = 1 WHERE id = 2;
UPDATE karte SET art = 'hinweis', version = NULL, ab = '1.8', bis = NULL, titel = NULL, punkte = NULL, text = 'Thanks for your feedback – 1.9 is already in the works.', aktiv = 1 WHERE id = 4;
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.8', 'es', 'Novedades en 1.8', '["Lo que está abierto se cierra antes", "Los datos aparecen con su juego", "Los restos atascados ya no bloquean"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'es', 'Gracias por vuestros comentarios: la 1.9 ya está en marcha.', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.8', 'pt', 'Novidades na 1.8', '["O que está aberto é fechado antes", "Os dados aparecem com o jogo certo", "Restos presos não bloqueiam mais"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'pt', 'Obrigado pelo feedback – a 1.9 já está em andamento.', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.8', 'fr', 'Nouveau dans 1.8', '["Ce qui tourne est fermé avant", "Les données vont avec le bon jeu", "Les restes bloqués ne gênent plus"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'fr', 'Merci pour vos retours – la 1.9 est déjà en préparation.', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.8', 'it', 'Novità in 1.8', '["Ciò che è aperto viene chiuso prima", "I dati stanno con il gioco giusto", "I resti bloccati non bloccano più"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'it', 'Grazie per i vostri feedback – la 1.9 è già in lavorazione.', 1);
-- Live-Zeile: pro Tag genau ein Satz, abwechselnd (Danke-Satz oben, dazu diese beiden). {eintraege}/{downloads} setzt der Worker täglich ein (abgerundet).
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'de', 'Über {eintraege} Einträge aufgeräumt – danke!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'de', 'Über {downloads} Downloads – danke!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'en', 'Over {eintraege} entries cleaned up – thank you!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'en', 'Over {downloads} downloads – thank you!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'es', 'Más de {eintraege} entradas limpiadas: ¡gracias!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'es', 'Más de {downloads} descargas: ¡gracias!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'pt', 'Mais de {eintraege} entradas limpas – obrigado!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'pt', 'Mais de {downloads} downloads – obrigado!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'fr', 'Plus de {eintraege} entrées nettoyées – merci !', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'fr', 'Plus de {downloads} téléchargements – merci !', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'it', 'Oltre {eintraege} voci ripulite – grazie!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.8', 'it', 'Oltre {downloads} download – grazie!', 1);
