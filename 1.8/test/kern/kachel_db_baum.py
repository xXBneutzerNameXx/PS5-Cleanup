#!/usr/bin/env python3
# NEU 1.0.10 (da_Chris86 12.11.2026 21:40): Sonys app.db und appinfo.db im Aufbau der PS5 Pro FW 12.00 (nur die Tabellen, die eine Kachel
# betreffen, Spalten wie dort) mit einer Kachel, die ein Programm direkt eingetragen hat - so wie TabShifter es macht (Zeilen einer anderen
# App kopiert, Kennung geändert). Aufruf: kachel_db_baum.py <ordner> [fall]   fall: normal | teilt | fremd | ausloeser | system | verweis | ohneliste | ps4teilt | ps4gruppe | ps4extern | ps4hdd | kaufvermerk | kaufvermerk_mehr | kaufvermerk_gegenseitig | startliste | startliste_anders
import sqlite3, sys, os
o = sys.argv[1]; fall = sys.argv[2] if len(sys.argv) > 2 else "normal"
os.makedirs(o, exist_ok=True)
for f in ("app.db", "appinfo.db"):
    if os.path.exists(os.path.join(o, f)): os.unlink(os.path.join(o, f))
U = "0284599307"
a = sqlite3.connect(os.path.join(o, "app.db"))
a.executescript(f"""
CREATE TABLE tbl_version(category TEXT NOT NULL,status INT,PRIMARY KEY(category));
CREATE TABLE tbl_contentinfo(titleId TEXT NOT NULL PRIMARY KEY,contentId TEXT,titleName TEXT,metaDataPath TEXT,installTime TEXT,mTime TEXT,promoteTime TEXT,
  size INT,uninstallable INT,contentLocation INT,hddLocation INT,externalHddAppStatus INT,localConceptId TEXT,pprDeeplinkUri TEXT,AppInfoJson TEXT);
CREATE TABLE tbl_conceptmetadata(localConceptId TEXT NOT NULL PRIMARY KEY,meta TEXT);
CREATE TABLE tbl_iconinfo_{U}(titleId TEXT NOT NULL PRIMARY KEY,titleName TEXT,localConceptId TEXT,installedDate TEXT,appDrmType INT,dispLocation INT,
  contentId TEXT,entSkuId TEXT,entRelatedTitles1 TEXT,entRelatedTitles2 TEXT,entId TEXT);   -- ent*: Kaufdaten wie auf der PS5 (#1443, NEU 1.8)
CREATE TABLE tbl_concepticoninfo_{U}(localConceptId TEXT NOT NULL PRIMARY KEY,primaryTitleId TEXT,conceptName TEXT);
CREATE TABLE tbl_group_{U}(groupId INT,itemId TEXT);
CREATE TABLE tbl_info_{U}(key TEXT NOT NULL PRIMARY KEY,value TEXT);
CREATE TABLE tbl_playlist_{U}(id INT,item TEXT);
CREATE TABLE tbl_addon_{U} (entitlementId TEXT NOT NULL,titleId TEXT,conceptId INT,packageType TEXT,subType TEXT,activeDate DATETIME,creationDate DATETIME,PRIMARY KEY(entitlementId));
CREATE TRIGGER trig_insert_drm_tbl_iconinfo_{U} after insert on tbl_iconinfo_{U} when new.appDrmType = 1 begin update tbl_iconinfo_{U} set appDrmType = 5 where titleId = new.titleId; end;
INSERT INTO tbl_version VALUES ('appinfo_sync_index', 17905);
""")
i = sqlite3.connect(os.path.join(o, "appinfo.db"))
i.executescript("""
CREATE TABLE tbl_version(category TEXT NOT NULL,status INT,PRIMARY KEY(category));
CREATE TABLE tbl_appinfo(titleId TEXT NOT NULL,metaDataId TEXT,key INT NOT NULL,val,PRIMARY KEY(titleId, metaDataId, key));
CREATE TABLE tbl_conceptinfo(local_concept_id TEXT NOT NULL,metadata_id TEXT,key INT NOT NULL,val,PRIMARY KEY(local_concept_id, key));
INSERT INTO tbl_version VALUES ('titles_have_no_catalog_content_version', 'NPXS40037,ORIG00001,');
""")
def titel(t, n, inst, u=1, lc=None, cid=None):
    lc = lc or f"cid:local:{t}"
    a.execute("INSERT INTO tbl_contentinfo VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (t, cid, n, f"/user/app/{t}/sce_sys", inst, inst, inst, 458752, u, 2, 0, 0, lc,
              "http://127.0.0.1:9090/", '{"TITLE_ID":"%s","_org_path":"/user/app/%s"}' % (t, t)))
    a.execute(f"INSERT INTO tbl_iconinfo_{U}(titleId,titleName,localConceptId,installedDate,appDrmType,dispLocation,contentId,entSkuId,entId) VALUES (?,?,?,?,?,?,?,?,?)",
              (t, n, lc, inst, 0, 188, cid, cid, cid and cid.split("-")[1][:9]))
    a.execute(f"INSERT OR IGNORE INTO tbl_concepticoninfo_{U} VALUES (?,?,?)", (lc, t, n))
    for k, v in (("TITLE", n), ("TITLE_ID", t), ("_org_path", f"/user/app/{t}"), ("DEEPLINK_URI", "http://127.0.0.1:9090/")):
        i.execute("INSERT INTO tbl_appinfo VALUES (?,?,?,?)", (t, "prior:internal:0", k, v))
titel("ORIG00001", "Ladeprogramm", "2026-11-09 20:56:39.764")                 # das Original (wie der Payload Manager)
titel("KOPI00001", "Kopie", "2026-11-09 20:56:39.764")                        # direkt eingetragen: Zeitpunkte der Kopie gleich
titel("KOPI00002", "Kopie mit Ordner", "2026-11-09 20:56:39.764")             # dasselbe, ihre Dateien sind noch da (aktive Kachel)
titel("GRUP00001", "Spiel", "2026-10-01 10:00:00.000", lc="cid:local:GEMEINSAM")
titel("GRUP00002", "Spiel PS4", "2026-10-01 11:00:00.000", lc="cid:local:GEMEINSAM")
titel("NPXS40037", "System", "2026-01-01 00:00:00.000", u=0)
titel("FEST00001", "nicht deinstallierbar", "2026-02-01 00:00:00.000", u=0)
titel("PPSA99177", "PKG-Homebrew", "2026-03-01 00:00:00.000", cid="UP9000-PPSA99177_00-ORBITSTORETV0001")   # mit Sony-Paket installiert
# NEU 1.3 (Meldung #87, 21.11.2026): PS4-Spiel, mit Sony-Paket installiert, Dateien später an Sony vorbei gelöscht - Sonys Zeilen stehen noch
titel("CUSA08877", "PS4-Spiel", "2026-10-15 18:00:00.000", cid="EP0000-CUSA08877_00-PS4SPIEL00000000")
a.execute(f"INSERT INTO tbl_group_{U} VALUES (1, 'KOPI00001')"); a.execute(f"INSERT INTO tbl_group_{U} VALUES (1, 'ORIG00001')")
a.execute(f"INSERT INTO tbl_info_{U} VALUES ('nsx_content_flag_KOPI00001', '{{\"deleted\":0}}')"); a.execute(f"INSERT INTO tbl_info_{U} VALUES ('nsx_content_flag_ORIG00001', '{{}}')")
a.execute("INSERT INTO tbl_conceptmetadata VALUES ('cid:local:ORIG00001', 'x')")
i.execute("INSERT INTO tbl_conceptinfo VALUES ('cid:local:KOPI00001', 'm', 'NAME', 'Kopie')"); i.execute("INSERT INTO tbl_conceptinfo VALUES ('cid:local:ORIG00001', 'm', 'NAME', 'Ladeprogramm')")
if fall == "fremd":      # die Kennung steht noch an einer Stelle, die keine bekannte Stelle einer Kachel ist
    a.execute(f"INSERT INTO tbl_playlist_{U} VALUES (1, 'KOPI00001')")
if fall == "ausloeser":  # ein Auslöser beim Löschen hätte unbekannte Folgen
    a.execute(f"CREATE TRIGGER t_weg AFTER DELETE ON tbl_contentinfo BEGIN DELETE FROM tbl_version; END")
if fall == "fremdtitel":  # NEU 1.7 (#1277): die Zeile eines ANDEREN Titels verweist (Spielgruppe) auf die Kennung - blind löschen träfe dessen Kachel
    a.execute(f"UPDATE tbl_iconinfo_{U} SET localConceptId='cid:local:KOPI00001' WHERE titleId='ORIG00001'")
if fall == "ausloeser_gross":   # Prüfung 646 B1: Tabellenname im Auslöser groß geschrieben
    a.execute("CREATE TRIGGER t_g AFTER DELETE ON TBL_CONTENTINFO BEGIN DELETE FROM tbl_version; END")
if fall == "ausloeser_begin":   # Prüfung 646 B1: "begin" im Namen des Auslösers
    a.execute("CREATE TRIGGER trg_begin_x AFTER DELETE ON tbl_contentinfo BEGIN DELETE FROM tbl_version; END")
if fall == "ausloeser_kommentar":   # Prüfung 646 B1: Kommentar zwischen DELETE und ON
    a.execute("CREATE TRIGGER t_k AFTER DELETE /*x*/ ON tbl_contentinfo BEGIN DELETE FROM tbl_version; END")
if fall == "ausloeser_update_rumpf":   # der eigentliche Fall #1290: UPDATE-Auslöser an eigener Tabelle, DELETE nur im Rumpf - feuert beim Austragen nie
    a.execute("CREATE TRIGGER t_u AFTER UPDATE ON tbl_contentinfo BEGIN DELETE FROM tbl_version; END")
if fall == "ausloeser_name":   # Prüfung 647 B1: Name in Anführungszeichen enthält "update on" - darf den Lösch-Auslöser nicht "harmlos" machen
    a.execute('CREATE TRIGGER "x-update on-y" AFTER DELETE ON tbl_contentinfo BEGIN DELETE FROM tbl_version; END')
if fall == "ausloeser_fremd":  # NEU 1.7 (#1290/#1098): Lösch-Auslöser NUR auf einer Tabelle, aus der wir nicht austragen - darf nicht mehr blockieren
    a.execute("CREATE TABLE tbl_log(x TEXT)")
    a.execute("CREATE TRIGGER t_fremd AFTER DELETE ON tbl_version BEGIN INSERT INTO tbl_log VALUES('x'); END")
if fall == "teilt":      # die Kopie teilt die Spielgruppe mit dem Original
    a.execute("UPDATE tbl_contentinfo SET localConceptId='cid:local:ORIG00001' WHERE titleId='KOPI00001'")
if fall == "verweis":    # Codex-Prüfung 171 (2): eine Tabelle in appinfo.db verweist über die Spielgruppe (ohne die Kennung im Text) auf die
    # Zeile, die beim Austragen wegfiele - danach wäre der Verweis kaputt, das muss erkannt und zurückgenommen werden
    for t in ("tbl_contentinfo", f"tbl_iconinfo_{U}", f"tbl_concepticoninfo_{U}"):
        a.execute(f"UPDATE {t} SET localConceptId='cid:local:K1' WHERE localConceptId='cid:local:KOPI00001'")
    i.execute("UPDATE tbl_conceptinfo SET local_concept_id='cid:local:K1' WHERE local_concept_id='cid:local:KOPI00001'")
    i.execute("CREATE TABLE tbl_verweis(lc TEXT, k INT, FOREIGN KEY(lc, k) REFERENCES tbl_conceptinfo(local_concept_id, key))")
    i.execute("INSERT INTO tbl_verweis VALUES ('cid:local:K1', 'NAME')")
if fall == "ohneliste":  # NEU 1.3: das PS4-Spiel steht nicht mehr in Sonys Titel-Liste, nur noch in den übrigen Tabellen
    a.execute("DELETE FROM tbl_contentinfo WHERE titleId='CUSA08877'")
if fall == "ps4teilt":   # NEU 1.3: das PS4-Spiel teilt seine Spielgruppe mit anderen Titeln
    for t in ("tbl_contentinfo", f"tbl_iconinfo_{U}"):
        a.execute(f"UPDATE {t} SET localConceptId='cid:local:GEMEINSAM' WHERE titleId='CUSA08877'")
    a.execute(f"DELETE FROM tbl_concepticoninfo_{U} WHERE localConceptId='cid:local:CUSA08877'")
if fall == "ps4gruppe":  # NEU 1.3: ohne Titel-Zeile, aber das Gruppen-Bild einer Gruppe, die andere Titel noch benutzen, nennt das PS4-Spiel
    a.execute("DELETE FROM tbl_contentinfo WHERE titleId='CUSA08877'")
    a.execute(f"DELETE FROM tbl_concepticoninfo_{U} WHERE localConceptId='cid:local:CUSA08877'")
    a.execute(f"UPDATE tbl_concepticoninfo_{U} SET primaryTitleId='CUSA08877' WHERE localConceptId='cid:local:GEMEINSAM'")
if fall == "ps4extern":  # NEU 1.3: ohne Titel-Zeile, laut Sony auf dem erweiterten Speicher (der gerade fehlen kann)
    a.execute("DELETE FROM tbl_contentinfo WHERE titleId='CUSA08877'")
    i.execute("UPDATE tbl_appinfo SET val='/mnt/ext0/user/app/CUSA08877' WHERE titleId='CUSA08877' AND key='_org_path'")
if fall == "ps4hdd":     # NEU 1.3: wie ps4extern, nur über die Angabe _hdd_location
    a.execute("DELETE FROM tbl_contentinfo WHERE titleId='CUSA08877'")
    i.execute("INSERT INTO tbl_appinfo VALUES ('CUSA08877', 'prior:internal:0', '_hdd_location', 1)")
# NEU 1.8 (#1443, da_Chris86 10.12.2026): Kaufvermerke ANDERER Titel nennen die Kennung - wie Spider-Man Remastered (Ultimate Edition,
# entRelatedTitles) und die PS4-Fassung (entSkuId = Produkt "PS4 & PS5") Miles Morales nennen. Diese Zeilen gehören den anderen Titeln.
if fall in ("kaufvermerk", "kaufvermerk_mehr", "kaufvermerk_gegenseitig"):
    a.execute(f"UPDATE tbl_iconinfo_{U} SET entRelatedTitles1='CUSA08877' WHERE titleId='ORIG00001'")            # installiert (in der Titel-Liste)
    a.execute(f"UPDATE tbl_iconinfo_{U} SET entSkuId='EP0000-CUSA08877_00-PS4SPIEL00000000' WHERE titleId='GRUP00002'")
if fall == "kaufvermerk_mehr":   # die fremde Zeile nennt die Kennung AUCH außerhalb der Kaufvermerke - bleibt unbekannte Stelle
    a.execute(f"UPDATE tbl_iconinfo_{U} SET titleName='CUSA08877 Bonus' WHERE titleId='ORIG00001'")
if fall == "kaufvermerk_gegenseitig":   # zwei tote Titel nennen sich gegenseitig (#1443: PPSA01417 <-> PPSA01468)
    titel("CUSA08878", "PS4-Spiel 2", "2026-10-15 18:00:00.000", cid="EP0000-CUSA08878_00-PS4SPIEL00000000")
    a.execute(f"UPDATE tbl_iconinfo_{U} SET entRelatedTitles2='CUSA08878' WHERE titleId='CUSA08877'")
    a.execute(f"UPDATE tbl_iconinfo_{U} SET entRelatedTitles1='CUSA08877' WHERE titleId='CUSA08878'")
if fall == "startliste":   # Sonys erste Kachel-Reihenfolge nennt den Titel noch (auf da_Chris86s PS5 so mit PPSA01325)
    a.execute(f"""INSERT INTO tbl_info_{U} VALUES ('init_order_list', '{{"title_list":[{{"titleId":"CUSA08877"}},{{"titleId":"NPXS40037"}}]}}')""")
if fall == "startliste_anders":   # derselbe Text unter einem anderen Schlüssel - bleibt unbekannte Stelle
    a.execute(f"""INSERT INTO tbl_info_{U} VALUES ('irgendwas', '{{"titleId":"CUSA08877"}}')""")
# NEU 1.8 (#1585, da_Chris86 11.12.2026): Sonys Zusatzinhalt-Tabelle nennt den toten Titel (Kaufdaten des Kontos, wie NieR in #1585)
if fall in ("zusatzinhalt", "zusatzinhalt_mehr"):
    a.execute(f"INSERT INTO tbl_addon_{U} VALUES ('EP0000-CUSA08877_00-DLC0000000000001', 'CUSA08877', NULL, NULL, NULL, NULL, NULL)")
    a.execute(f"INSERT INTO tbl_addon_{U} VALUES ('EP0000-CUSA08877_00-DLC0000000000002', 'CUSA08877', NULL, NULL, NULL, NULL, NULL)")
if fall == "zusatzinhalt_ohne_ent":   # Prüfung 659 B4: anderer Aufbau ohne entitlementId - unbekannte Stelle, nichts geändert
    a.execute(f"DROP TABLE tbl_addon_{U}")
    a.execute(f"CREATE TABLE tbl_addon_{U} (addonId TEXT NOT NULL PRIMARY KEY, titleId TEXT)")
    a.execute(f"INSERT INTO tbl_addon_{U} VALUES ('DLC0000000000001', 'CUSA08877')")
if fall == "zusatzinhalt_mehr":   # die Kennung steht auch in einer anderen Spalte - bleibt unbekannte Stelle
    a.execute(f"UPDATE tbl_addon_{U} SET subType='CUSA08877' WHERE entitlementId LIKE '%DLC0000000000002'")
a.commit(); a.close(); i.commit(); i.close()
