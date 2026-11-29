-- 28.11.2026: Download-Zähler der Not-Download-Seite (nur Datei, Tag, Anzahl)
CREATE TABLE IF NOT EXISTS downloads (
  tag    TEXT    NOT NULL,              -- JJJJ-MM-TT (UTC)
  datei  TEXT    NOT NULL,
  anzahl INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (tag, datei)
);
