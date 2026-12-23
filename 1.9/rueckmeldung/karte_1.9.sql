-- 15.12.2026 Claude: Live-Kästchen 1.9 - erst zum Release 1.9 ausführen (Inhalt vorher mit da_Chris86 abstimmen):
--   npx wrangler d1 execute ps5cleanup-feedback --remote --file karte_1.9.sql
-- Oben "Neu in 1.9" mit 3 Punkten (22.12.2026 da_Chris86: Sichern & Wiederherstellen als erster Punkt, statt "Sammelordner werden aufgeteilt"), alle 10 Sprachen (Worker kennt seit 1.9 ar/ru/pl/tr, Prüfung 679 D-4). Titel wie der eingebaute Text der App.
-- Unten die Live-Zeile (art hinweis, ab 1.9). Der englische Tester-Aufruf fürs Arabische (karte_arabisch_tester.sql) entfällt damit.
DELETE FROM karte WHERE id > 4;
UPDATE karte SET art = 'eigen', version = '1.9', ab = NULL, bis = NULL, titel = 'Neu in 1.9', punkte = '["Sichern & Wiederherstellen", "4 neue Sprachen, 10 insgesamt", "Klare Hinweise statt Fehlermeldung"]', text = NULL, aktiv = 1 WHERE id = 1;
UPDATE karte SET art = 'hinweis', version = NULL, ab = '1.9', bis = NULL, titel = NULL, punkte = NULL, text = 'Danke für eure Rückmeldungen!', aktiv = 1 WHERE id = 3;
UPDATE karte SET art = 'eigen', version = '1.9', ab = NULL, bis = NULL, titel = 'New in 1.9', punkte = '["Back up & restore", "4 new languages, 10 in total", "Clear hints instead of errors"]', text = NULL, aktiv = 1 WHERE id = 2;
UPDATE karte SET art = 'hinweis', version = NULL, ab = '1.9', bis = NULL, titel = NULL, punkte = NULL, text = 'Thanks for your feedback!', aktiv = 1 WHERE id = 4;
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'es', 'Novedades en 1.9', '["Copia y restauración", "4 idiomas nuevos, 10 en total", "Avisos claros en vez de errores"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'es', '¡Gracias por vuestros comentarios!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'pt', 'Novidades em 1.9', '["Backup e restauração", "4 idiomas novos, 10 no total", "Avisos claros em vez de erros"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'pt', 'Obrigado pelo feedback!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'fr', 'Nouveau dans 1.9', '["Sauvegarde et restauration", "4 nouvelles langues, 10 au total", "Des indications claires"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'fr', 'Merci pour vos retours !', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'it', 'Novità in 1.9', '["Backup e ripristino", "4 nuove lingue, 10 in tutto", "Avvisi chiari invece di errori"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'it', 'Grazie per i vostri feedback!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'ar', 'جديد في 1.9', '["النسخ الاحتياطي والاستعادة", "4 لغات جديدة، 10 إجمالًا", "تنبيهات واضحة بدل الأخطاء"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'ar', 'شكرًا على ملاحظاتكم!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'ru', 'Новое в 1.9', '["Бэкап и восстановление", "4 новых языка, всего 10", "Понятные подсказки вместо ошибок"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'ru', 'Спасибо за ваши отзывы!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'pl', 'Nowości w 1.9', '["Kopia i przywracanie", "4 nowe języki, razem 10", "Jasne wskazówki zamiast błędów"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'pl', 'Dziękuję za wasze opinie!', 1);
INSERT INTO karte (art, version, sprache, titel, punkte, aktiv) VALUES ('eigen', '1.9', 'tr', '1.9 içindeki yenilikler', '["Yedekle ve geri yükle", "4 yeni dil, toplam 10", "Hata yerine açık ipuçları"]', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'tr', 'Geri bildirimlerin için teşekkürler!', 1);
-- Prüfung 681: die Zähl-Hinweise wie in 1.8 (pro Tag ein Satz, abwechselnd mit dem Danke-Satz), jetzt in allen 10 Sprachen. {eintraege}/{downloads} setzt der Worker täglich ein (abgerundet, Zahlformat je Sprache: zahlText).
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'de', 'Über {eintraege} Einträge aufgeräumt – danke!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'de', 'Über {downloads} Downloads – danke!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'en', 'Over {eintraege} entries cleaned up – thank you!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'en', 'Over {downloads} downloads – thank you!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'es', 'Más de {eintraege} entradas limpiadas: ¡gracias!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'es', 'Más de {downloads} descargas: ¡gracias!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'pt', 'Mais de {eintraege} entradas limpas – obrigado!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'pt', 'Mais de {downloads} downloads – obrigado!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'fr', 'Plus de {eintraege} entrées nettoyées – merci !', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'fr', 'Plus de {downloads} téléchargements – merci !', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'it', 'Oltre {eintraege} voci ripulite – grazie!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'it', 'Oltre {downloads} download – grazie!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'ar', 'تم تنظيف أكثر من {eintraege} عنصر – شكرًا!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'ar', 'أكثر من {downloads} تنزيل – شكرًا!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'ru', 'Очищено более {eintraege} элементов – спасибо!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'ru', 'Более {downloads} загрузок – спасибо!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'pl', 'Ponad {eintraege} posprzątanych pozycji – dziękuję!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'pl', 'Ponad {downloads} pobrań – dziękuję!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'tr', 'Temizlenen öğe sayısı {eintraege} üzerinde – teşekkürler!', 1);
INSERT INTO karte (art, ab, sprache, text, aktiv) VALUES ('hinweis', '1.9', 'tr', 'İndirme sayısı {downloads} üzerinde – teşekkürler!', 1);
