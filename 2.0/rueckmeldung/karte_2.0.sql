-- 31.12.2026: Live-Kästchen 2.0 - erst zur Veröffentlichung von 2.0 ausführen (Inhalt vorher mit da_Chris86 abstimmen):
--   npx wrangler d1 execute ps5cleanup-feedback --remote --file karte_2.0.sql
-- "Neu in 2.0" mit 3 Punkten in 10 Sprachen, Wortlaut wie in den Änderungslisten. Die Live-Zeilen (art hinweis) gelten ab 2.0: in 1.9 nähme die Zeile dem dritten Punkt den Platz (Bild geprüft, Deutsch).
DELETE FROM karte WHERE id > 4;
UPDATE karte SET art = 'eigen', version = '2.0', ab = NULL, bis = NULL, titel = 'Neu in 2.0', punkte = '["Ganz neue Oberfläche mit Kacheln", "Firmware 14.00 bis 14.42", "Zurückholen ohne Spielstart"]', text = NULL, aktiv = 1 WHERE id = 1;
UPDATE karte SET art = 'hinweis', version = NULL, ab = '2.0', bis = NULL, titel = NULL, punkte = NULL, text = 'Danke für eure Rückmeldungen!', aktiv = 1 WHERE id = 3;
UPDATE karte SET art = 'eigen', version = '2.0', ab = NULL, bis = NULL, titel = 'New in 2.0', punkte = '["All-new interface with tiles", "Firmware 14.00 to 14.42", "Restore without starting the game"]', text = NULL, aktiv = 1 WHERE id = 2;
UPDATE karte SET art = 'hinweis', version = NULL, ab = '2.0', bis = NULL, titel = NULL, punkte = NULL, text = 'Thanks for your feedback!', aktiv = 1 WHERE id = 4;
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'es', 'Novedades en 2.0', '["Interfaz totalmente nueva con iconos", "Firmware de 14.00 a 14.42", "Restaurar sin iniciar el juego"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'es', '¡Gracias por vuestros comentarios!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'pt', 'Novidades em 2.0', '["Interface totalmente nova com ícones", "Firmware 14.00 a 14.42", "Restaurar sem iniciar o jogo"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'pt', 'Obrigado pelo feedback!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'fr', 'Nouveau dans 2.0', '["Toute nouvelle interface à vignettes", "Firmwares 14.00 à 14.42", "Restaurer sans lancer le jeu"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'fr', 'Merci pour vos retours !', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'it', 'Novità in 2.0', '["Interfaccia tutta nuova con icone", "Firmware da 14.00 a 14.42", "Ripristino senza avviare il gioco"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'it', 'Grazie per i vostri feedback!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'ar', 'جديد في 2.0', '["واجهة جديدة بالكامل بالأيقونات", "البرنامج الثابت 14.00 إلى 14.42", "الاستعادة دون تشغيل اللعبة"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'ar', 'شكرًا على ملاحظاتكم!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'ru', 'Новое в 2.0', '["Новый интерфейс с плитками", "Прошивки от 14.00 до 14.42", "Восстановление без запуска игры"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'ru', 'Спасибо за ваши отзывы!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'pl', 'Nowości w 2.0', '["Zupełnie nowy interfejs z kafelkami", "Firmware od 14.00 do 14.42", "Przywracanie bez uruchamiania gry"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'pl', 'Dziękuję za wasze opinie!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '2.0', 'tr', '2.0 içindeki yenilikler', '["Simgelerle tamamen yeni arayüz", "Firmware 14.00 ile 14.42 arası", "Oyunu başlatmadan geri yükleme"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'tr', 'Geri bildirimlerin için teşekkürler!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'de', 'Über {eintraege} Einträge aufgeräumt – danke!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'de', 'Über {downloads} Downloads – danke!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'en', 'Over {eintraege} entries cleaned up – thank you!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'en', 'Over {downloads} downloads – thank you!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'es', 'Más de {eintraege} entradas limpiadas: ¡gracias!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'es', 'Más de {downloads} descargas: ¡gracias!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'pt', 'Mais de {eintraege} entradas limpas – obrigado!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'pt', 'Mais de {downloads} downloads – obrigado!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'fr', 'Plus de {eintraege} entrées nettoyées – merci !', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'fr', 'Plus de {downloads} téléchargements – merci !', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'it', 'Oltre {eintraege} voci ripulite – grazie!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'it', 'Oltre {downloads} download – grazie!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'ar', 'تم تنظيف أكثر من {eintraege} عنصر – شكرًا!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'ar', 'أكثر من {downloads} تنزيل – شكرًا!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'ru', 'Очищено более {eintraege} элементов – спасибо!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'ru', 'Более {downloads} загрузок – спасибо!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'pl', 'Ponad {eintraege} posprzątanych pozycji – dziękuję!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'pl', 'Ponad {downloads} pobrań – dziękuję!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'tr', 'Temizlenen öğe sayısı {eintraege} üzerinde – teşekkürler!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '2.0', 'tr', 'İndirme sayısı {downloads} üzerinde – teşekkürler!', 1);
-- Wer noch 1.8 oder 1.9 hat: goldenes Kästchen "Neu in 2.0" beim Update-Hinweis (E-3112-05). Ohne diese Zeilen nimmt das Programm die Überschriften aus dem
-- Veröffentlichungstext, außer auf Deutsch immer die englischen. Bis 1.7 liest das Programm nur den Veröffentlichungstext.
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'de', 'Neu in 2.0', '["Ganz neue Oberfläche mit Kacheln", "Firmware 14.00 bis 14.42", "Zurückholen ohne Spielstart"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'en', 'New in 2.0', '["All-new interface with tiles", "Firmware 14.00 to 14.42", "Restore without starting the game"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'es', 'Novedades en 2.0', '["Interfaz totalmente nueva con iconos", "Firmware de 14.00 a 14.42", "Restaurar sin iniciar el juego"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'pt', 'Novidades em 2.0', '["Interface totalmente nova com ícones", "Firmware 14.00 a 14.42", "Restaurar sem iniciar o jogo"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'fr', 'Nouveau dans 2.0', '["Toute nouvelle interface à vignettes", "Firmwares 14.00 à 14.42", "Restaurer sans lancer le jeu"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'it', 'Novità in 2.0', '["Interfaccia tutta nuova con icone", "Firmware da 14.00 a 14.42", "Ripristino senza avviare il gioco"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'ar', 'جديد في 2.0', '["واجهة جديدة بالكامل بالأيقونات", "البرنامج الثابت 14.00 إلى 14.42", "الاستعادة دون تشغيل اللعبة"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'ru', 'Новое в 2.0', '["Новый интерфейс с плитками", "Прошивки от 14.00 до 14.42", "Восстановление без запуска игры"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'pl', 'Nowości w 2.0', '["Zupełnie nowy interfejs z kafelkami", "Firmware od 14.00 do 14.42", "Przywracanie bez uruchamiania gry"]', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('update', '2.0', 'tr', '2.0 içindeki yenilikler', '["Simgelerle tamamen yeni arayüz", "Firmware 14.00 ile 14.42 arası", "Oyunu başlatmadan geri yükleme"]', 1);
