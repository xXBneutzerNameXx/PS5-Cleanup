#!/usr/bin/env python3
# NEU 1.0.10 (da_Chris86 12.11.2026 21:40): Sonys app.db und appinfo.db im Aufbau der PS5 Pro FW 12.00 (nur die Tabellen, die eine Kachel
# betreffen, Spalten wie dort) mit einer Kachel, die ein Programm direkt eingetragen hat - so wie TabShifter es macht (Zeilen einer anderen
# App kopiert, Kennung geändert). Aufruf: kachel_db_baum.py <ordner> [fall]   fall: normal | teilt | fremd | ausloeser | system | verweis | ohneliste | ps4teilt | ps4gruppe | ps4extern | ps4hdd | kaufvermerk | kaufvermerk_mehr | kaufvermerk_gegenseitig | startliste | startliste_anders | paketangabe | paketangabe_pfad | paketangabe_mehr
import sqlite3, sys, os
o = sys.argv[1]; fall = sys.argv[2] if len(sys.argv) > 2 else "normal"
os.makedirs(o, exist_ok=True)
for f in ("app.db", "appinfo.db"):
    if os.path.exists(os.path.join(o, f)): os.unlink(os.path.join(o, f))
U = "0437918234"
a = sqlite3.connect(os.path.join(o, "app.db"))
a.executescript(f"""
CREATE TABLE tbl_version(category TEXT NOT NULL,status INT,PRIMARY KEY(category));
CREATE TABLE tbl_contentinfo(titleId TEXT NOT NULL PRIMARY KEY,contentId TEXT,titleName TEXT,metaDataPath TEXT,installTime TEXT,mTime TEXT,promoteTime TEXT,
  size INT,uninstallable INT,contentLocation INT,hddLocation INT,externalHddAppStatus INT,localConceptId TEXT,pprDeeplinkUri TEXT,AppInfoJson TEXT);
CREATE TABLE tbl_conceptmetadata(localConceptId TEXT NOT NULL PRIMARY KEY,meta TEXT);
CREATE TABLE tbl_iconinfo_{U}(titleId TEXT NOT NULL PRIMARY KEY,titleName TEXT,localConceptId TEXT,installedDate TEXT,appDrmType INT,dispLocation INT,
  contentId TEXT,entSkuId TEXT,entRelatedTitles1 TEXT,entRelatedTitles2 TEXT,entId TEXT);   -- ent*: Kaufdaten wie auf der PS5 (#1443, NEU 1.8)
CREATE TABLE tbl_concepticoninfo_{U}(localConceptId TEXT NOT NULL PRIMARY KEY,primaryTitleId TEXT,conceptName TEXT,icon0Info TEXT,ucmIcon0Info TEXT,pic0Info TEXT,ucmPic0Info TEXT);   -- Bild-Angaben wie auf der PS5 (NEU 1.9, #2181)
CREATE TABLE tbl_group_{U}(groupId INT,itemId TEXT);
CREATE TABLE tbl_info_{U}(key TEXT NOT NULL PRIMARY KEY,value TEXT);
CREATE TABLE tbl_playlist_{U}(id INT,item TEXT);
CREATE TABLE tbl_addon_{U} (entitlementId TEXT NOT NULL,titleId TEXT,conceptId INT,packageType TEXT,subType TEXT,activeDate DATETIME,creationDate DATETIME,PRIMARY KEY(entitlementId));
CREATE TRIGGER trig_insert_drm_tbl_iconinfo_{U} after insert on tbl_iconinfo_{U} when new.appDrmType = 1 begin update tbl_iconinfo_{U} set appDrmType = 5 where titleId = new.titleId; end;
CREATE TRIGGER "trig_update_drm_tbl_iconinfo_{U}" after update of appDrmType on "tbl_iconinfo_{U}" when new.appDrmType=1 begin update "tbl_iconinfo_{U}" set appDrmType=5 where titleId=new.titleId; end;   -- beide legt kstuff an (NEU 2.1, genau so auf der .43)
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
              (t, n, lc, inst, 0, 188, cid, None, None))   # NEU 2.1: installiert, aber nicht gekauft - entSkuId/entId sind Kaufdaten; was das Konto kennt, prüft der Fall scp_bib
    a.execute(f"INSERT OR IGNORE INTO tbl_concepticoninfo_{U}(localConceptId,primaryTitleId,conceptName,icon0Info) VALUES (?,?,?,?)", (lc, t, n, f"/user/appmeta/{t}/icon0.png"))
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
# NEU 2.0 (28.12.2026, wie auf der .44): der Titel ist in der Bibliothek ausgeblendet (Einstellung des Kontos)
if fall in ("ausgeblendet", "ausgeblendet_anders"):
    a.execute(f"INSERT INTO tbl_info_{U} VALUES ('hidden_item_CUSA08877', ?)", ("CUSA08877" if fall == "ausgeblendet" else "CUSA08877 x",))
    a.execute(f"INSERT INTO tbl_info_{U} VALUES ('hidden_item_ORIG00001', 'ORIG00001')")   # fremde Zeile, bleibt in jedem Fall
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
# NEU 2.0 (#2910, Harry Potter: Quidditch Champions): die Paket-Angaben (param.json) eines ANDEREN installierten Titels nennen den toten
# Titel - in app.db (AppInfoJson) und appinfo.db (val), wie SAVE_DATA_TRANSFER_TITLE_ID_LIST_PS4 auf da_Chris86s PS5
if fall in ("paketangabe", "paketangabe_pfad", "paketangabe_mehr"):
    a.execute("UPDATE tbl_contentinfo SET AppInfoJson='{\"TITLE_ID\":\"ORIG00001\",\"SAVE_DATA_TRANSFER_TITLE_ID_LIST_PS4\":\"CUSA08877\"}' WHERE titleId='ORIG00001'")
    i.execute("INSERT INTO tbl_appinfo VALUES ('ORIG00001', 'm', 'SAVE_DATA_TRANSFER_TITLE_ID_LIST_PS4', 'CUSA08877')")
if fall == "paketangabe_pfad":   # die Angabe ist ein Pfad in den Ordner der Kennung - bleibt unbekannte Stelle
    i.execute("INSERT INTO tbl_appinfo VALUES ('ORIG00001', 'm', 'irgendein_pfad', '/user/app/CUSA08877')")
if fall == "paketangabe_mehr":   # die Zeile nennt die Kennung auch in einer anderen Spalte - bleibt unbekannte Stelle
    a.execute("UPDATE tbl_contentinfo SET titleName='CUSA08877 Bonus' WHERE titleId='ORIG00001'")
# NEU 1.9 (#2181, Tennis World Tour 2): die PS4-Fassung ist nur noch ein Eintrag; die Zeile der Spielgruppe nennt als Haupttitel die
# PS5-Fassung (nicht installiert) und als Bild (ucmIcon0Info) die Datei der PS4-Fassung - mit einer anderen Spielgruppe als der Eintrag
# (sonst hätte 1.8 sie schon als eigene Zeile erkannt); dazu die Angaben dieser Spielgruppe (wie auf der PS5: jede Spielgruppe hat welche)
def konzept_zeile(tid, lc="cid:scp:TENNIS", haupt="PPSA02019", u=U, ucm=None, pic=None):
    a.execute(f"INSERT INTO tbl_concepticoninfo_{u}(localConceptId,primaryTitleId,conceptName,icon0Info,ucmIcon0Info,ucmPic0Info) VALUES (?,?,?,?,?,?)",
              (lc, haupt, "Tennis", f"/user/appmeta/{haupt}/icon0.png", ucm if ucm is not None else f"/user/appmeta/{tid}/icon0.png?ts=1", pic))
    a.execute("INSERT INTO tbl_conceptmetadata VALUES (?, 'm')", (lc,))
    i.execute("INSERT INTO tbl_conceptinfo VALUES (?, 'm', 'NAME', 'Tennis')", (lc,)); i.execute("INSERT INTO tbl_conceptinfo VALUES (?, 'm', 'DESC', 'Sport')", (lc,))
if fall.startswith("konzept") and fall != "konzept_homebrew":
    a.execute(f"DELETE FROM tbl_concepticoninfo_{U} WHERE localConceptId='cid:local:CUSA08877'")
    if fall == "konzept_pic": konzept_zeile("CUSA08877", ucm="", pic="/user/appmeta/CUSA08877/pic0.png")
    elif fall == "konzept_pic0":
        konzept_zeile("CUSA08877", ucm="")
        a.execute(f"UPDATE tbl_concepticoninfo_{U} SET pic0Info='/user/appmeta/CUSA08877/pic0.png' WHERE localConceptId='cid:scp:TENNIS'")
    else: konzept_zeile("CUSA08877")
if fall == "konzept_homebrew":   # derselbe Fall bei einer direkt eingetragenen Kachel (ohne Sony-Paket, Weg ohne "rest")
    a.execute(f"DELETE FROM tbl_concepticoninfo_{U} WHERE localConceptId='cid:local:KOPI00001'")
    konzept_zeile("KOPI00001", lc="cid:scp:KOPIE", haupt="PPSA02020")
if fall == "konzept_gleich":
    for t in ("tbl_contentinfo", f"tbl_iconinfo_{U}"):
        a.execute(f"UPDATE {t} SET localConceptId='cid:scp:TENNIS' WHERE titleId='CUSA08877'")
if fall == "konzept_ohneliste":   # der Eintrag steht nicht mehr in Sonys Titel-Liste (Spielgruppe dann unbekannt, ?2 leer)
    a.execute("DELETE FROM tbl_contentinfo WHERE titleId='CUSA08877'")
if fall.startswith("konzept_zwei"):   # ein zweiter Benutzer (Prüfung 687: die Angaben einer Spielgruppe gelten für alle Benutzer)
    V = "0999999999"
    a.execute(f"CREATE TABLE tbl_iconinfo_{V} AS SELECT * FROM tbl_iconinfo_{U} WHERE 0")
    a.execute(f"CREATE TABLE tbl_concepticoninfo_{V} AS SELECT * FROM tbl_concepticoninfo_{U} WHERE 0")
    if fall == "konzept_zwei":   # dort hat die PS5-Fassung noch eine Kachel - nichts geändert
        a.execute(f"INSERT INTO tbl_iconinfo_{V}(titleId,titleName,localConceptId) VALUES ('PPSA02019','Tennis PS5','cid:scp:ZWEI')")
    if fall == "konzept_zwei_gruppe":   # dort führt eine Spielgruppen-Zeile dieselbe Spielgruppe (ohne die Kennung) - nichts geändert
        a.execute(f"INSERT INTO tbl_concepticoninfo_{V}(localConceptId,primaryTitleId,conceptName) VALUES ('cid:scp:TENNIS','ANDR00001','Tennis')")
    if fall == "konzept_zwei_beide":   # Prüfung 688 (P2): beide Benutzer haben dieselbe verwaiste Zeile - beide gehen mit
        a.execute(f"INSERT INTO tbl_concepticoninfo_{V}(localConceptId,primaryTitleId,conceptName,icon0Info,ucmIcon0Info) VALUES "
                  "('cid:scp:TENNIS','PPSA02019','Tennis','/user/appmeta/PPSA02019/icon0.png','/user/appmeta/CUSA08877/icon0.png?ts=1')")
    if fall == "konzept_zwei_dritter":   # dort hat ein dritter Titel eine Kachel mit dieser Spielgruppe - nichts geändert
        a.execute(f"INSERT INTO tbl_iconinfo_{V}(titleId,titleName,localConceptId) VALUES ('DRIT00001','Tennis Demo','cid:scp:TENNIS')")
    if fall == "konzept_zwei_haupt":   # dort führt eine Spielgruppen-Zeile den Haupttitel unter anderer Spielgruppe - nichts geändert
        a.execute(f"INSERT INTO tbl_concepticoninfo_{V}(localConceptId,primaryTitleId,conceptName) VALUES ('cid:scp:ANDERS','PPSA02019','Tennis')")
if fall == "konzept_installiert":   # die PS5-Fassung ist installiert - ihre Zeile bleibt, nichts geändert
    titel("PPSA02019", "Tennis PS5", "2026-10-01 10:00:00.000", lc="cid:scp:TENNIS2")
if fall == "konzept_kachel":   # die PS5-Fassung hat noch eine Kachel (tbl_iconinfo), steht aber nicht in der Titel-Liste - nichts geändert
    a.execute(f"INSERT INTO tbl_iconinfo_{U}(titleId,titleName,localConceptId) VALUES ('PPSA02019','Tennis PS5','cid:scp:TENNIS3')")
if fall == "konzept_geteilt":   # ein anderer installierter Titel benutzt dieselbe Spielgruppe - nichts geändert
    a.execute("UPDATE tbl_contentinfo SET localConceptId='cid:scp:TENNIS' WHERE titleId='GRUP00001'")
if fall == "konzept_dritter":   # Prüfung 686 P3-1: ein dritter Titel steht nur noch als Kachel mit dieser Spielgruppe - nichts geändert
    a.execute(f"INSERT INTO tbl_iconinfo_{U}(titleId,titleName,localConceptId) VALUES ('DRIT00001','Tennis Demo','cid:scp:TENNIS')")
if fall == "konzept_andere_spalte":   # die Kennung steht in der fremden Zeile nicht im Bild, sondern im Namen - unbekannte Stelle
    a.execute(f"UPDATE tbl_concepticoninfo_{U} SET ucmIcon0Info='/user/appmeta/PPSA02019/x.png', conceptName='CUSA08877' WHERE localConceptId='cid:scp:TENNIS'")
if fall == "konzept_auch_name":   # Prüfung 686 P3-3: im Bild UND im Namen - unbekannte Stelle
    a.execute(f"UPDATE tbl_concepticoninfo_{U} SET conceptName='Tennis CUSA08877' WHERE localConceptId='cid:scp:TENNIS'")
if fall == "konzept_liste":   # Prüfung 688: Wiedergabeliste im echten Aufbau, ein anderer Titel mit dieser Spielgruppe steht darin - nichts geändert
    a.execute(f"DROP TABLE tbl_playlist_{U}")
    a.execute(f"CREATE TABLE tbl_playlist_{U}(titleId TEXT, playlistId TEXT, localConceptId TEXT)")
    a.execute(f"INSERT INTO tbl_playlist_{U} VALUES ('ANDR00002', 'p1', 'cid:scp:TENNIS')")
if fall == "konzept_liste_leer":   # dieselbe Tabelle ohne Bezug - ausgetragen
    a.execute(f"DROP TABLE tbl_playlist_{U}")
    a.execute(f"CREATE TABLE tbl_playlist_{U}(titleId TEXT, playlistId TEXT, localConceptId TEXT)")
    a.execute(f"INSERT INTO tbl_playlist_{U} VALUES ('ANDR00002', 'p1', 'cid:scp:SONST')")
if fall == "konzept_liste_anders":   # Wiedergabeliste ohne Spielgruppen-Spalte, aber mit Zeilen: Regel aus, nichts geändert (Prüfung 689)
    a.execute(f"INSERT INTO tbl_playlist_{U} VALUES (1, 'ANDR00002')")
if fall == "konzept_liste_haupt":   # die Wiedergabeliste nennt den Haupttitel - nichts geändert
    a.execute(f"DROP TABLE tbl_playlist_{U}")
    a.execute(f"CREATE TABLE tbl_playlist_{U}(titleId TEXT, playlistId TEXT, localConceptId TEXT)")
    a.execute(f"INSERT INTO tbl_playlist_{U} VALUES ('PPSA02019', 'p1', 'cid:scp:SONST')")
if fall == "konzept_zwei_name":   # Prüfung 689: der zweite Benutzer trägt die Kennung in einer Nicht-Bild-Spalte - bremst
    a.execute(f"INSERT INTO tbl_concepticoninfo_{V}(localConceptId,primaryTitleId,conceptName) VALUES ('cid:scp:TENNIS','PPSA02019','Tennis CUSA08877')")   # Tabellen legt der Zweig konzept_zwei* an
if fall == "konzept_angabe_kennung":   # eine Angabe der Spielgruppe nennt die Kennung selbst - unbekannte Stelle, nichts geändert
    i.execute("INSERT INTO tbl_conceptinfo VALUES ('cid:scp:TENNIS', 'm', 'ALT', 'CUSA08877')")
if fall == "konzept_ohne_spalte":   # Kachel-Tabelle ohne Spalte localConceptId (anderer Aufbau): wie bisher, nichts geändert
    a.execute(f"ALTER TABLE tbl_iconinfo_{U} DROP COLUMN localConceptId")
# NEU 2.1 (F-082): echtes PS5-Spiel mit Sonys Konzeptnummer (cid:scp:...): 30 Angaben der Spielgruppe, nur drei nennen die Kennung (so auf .43 und .44). Bis 2.0
# zählte Cleanup alle 30 und brach mit "unbekannte Stelle" ab. scp = nie gekauft, scp_bib = das Konto kennt es (gekauft), dazu die nie installierte
# Schwester-Fassung in derselben Spielgruppe und ein zweites Konto, das es nicht kennt.
if fall.startswith("scp"):
    L = "cid:scp:0000000010001234"; V = "0999999999"
    for sp in ("utmTitleName TEXT", "lastAccessTime TEXT", "lastAccessIndex INT", "lastPlayedDate TEXT", "recentActivityDatePlayedOrInstalled TEXT", "installStatus INT", "deeplinkUri TEXT", "emsPushedFlag INT"): a.execute(f"ALTER TABLE tbl_iconinfo_{U} ADD COLUMN {sp}")
    for sp in ("ucmConceptName TEXT", "lastAccessIndex INT", "promoteTime TEXT", "metaDataPath TEXT", "deeplinkUri TEXT"): a.execute(f"ALTER TABLE tbl_concepticoninfo_{U} ADD COLUMN {sp}")
    titel("PPSA77001", "PS5-Spiel", "2026-12-01 18:00:00.000", lc=L, cid="EP0000-PPSA77001_00-PS5SPIEL00000000")
    a.execute(f"UPDATE tbl_iconinfo_{U} SET lastAccessTime='2026-12-02', lastAccessIndex=77, lastPlayedDate='2026-12-02', recentActivityDatePlayedOrInstalled='2026-12-03', installStatus=2, dispLocation=138, deeplinkUri='psgm:play?id=PPSA77001', emsPushedFlag=1, entSkuId=NULL, entId=NULL WHERE titleId='PPSA77001'")
    a.execute(f"UPDATE tbl_concepticoninfo_{U} SET lastAccessIndex=77, promoteTime='2026-12-01', metaDataPath='/user/appmeta/PPSA77001', deeplinkUri='psgm:play?id=PPSA77001', pic0Info='/user/appmeta/PPSA77001/pic0.dds' WHERE localConceptId=?", (L,))
    a.execute("INSERT INTO tbl_conceptmetadata VALUES (?, 'm')", (L,)); a.execute(f"INSERT INTO tbl_info_{U} VALUES ('nsx_content_flag_PPSA77001', '{{}}')")
    for q in range(27): i.execute("INSERT INTO tbl_conceptinfo VALUES (?, 'm', ?, ?)", (L, f"ANGABE{q}", f"Wert {q}"))
    for q, w in (("primary_title_id", "PPSA77001"), ("hubapp_uri", "pshub:PPSA77001"), ("deeplink_uri", "psgm:play?id=PPSA77001")): i.execute("INSERT INTO tbl_conceptinfo VALUES (?, 'm', ?, ?)", (L, q, w))
    if fall == "scp_fremd": a.execute(f"INSERT INTO tbl_playlist_{U} VALUES (1, 'PPSA77001')")   # Gegenprobe: eine wirklich unbekannte Stelle bremst weiter
    if fall == "scp_fremd_angabe": i.execute("INSERT INTO tbl_conceptinfo VALUES ('cid:scp:0000000010009999', 'm', 'andere', 'PPSA77001')")   # ... auch in der Tabelle der Spielgruppen selbst
    if fall.startswith("scp_bib"):
        for x in ("iconinfo", "concepticoninfo"):   # zweites Konto: dieselbe Kachel, kennt das Spiel nicht
            a.execute(f"CREATE TABLE tbl_{x}_{V} AS SELECT * FROM tbl_{x}_{U}")
        a.execute(f"UPDATE tbl_iconinfo_{U} SET utmTitleName='PS5-Spiel', entSkuId='EP0000-PPSA77001_00-PS5SPIEL00000000', entRelatedTitles1='CUSA77001' WHERE titleId='PPSA77001'")
        a.execute(f"UPDATE tbl_concepticoninfo_{U} SET ucmConceptName='PS5-Spiel', ucmIcon0Info='/user/appmeta/PPSA77001/icon0.png' WHERE localConceptId=?", (L,))
        a.execute(f"INSERT INTO tbl_iconinfo_{U}(titleId,titleName,utmTitleName,localConceptId,dispLocation,entSkuId,entRelatedTitles1,installStatus,lastAccessIndex) VALUES ('CUSA77001','PS4-Fassung','PS4-Fassung',?,10,'EP0000-CUSA77001_00-X','PPSA77001',0,0)", (L,))
    # Prüfung 797 P3-1: ein Auslöser, der beim Zurücksetzen feuert (jede Änderung, oder genau eine Spalte, die wir setzen) - und einer für eine Spalte, die wir nie setzen
    if fall == "scp_bib_ausloeser": a.execute(f"CREATE TRIGGER t_jede AFTER UPDATE ON tbl_concepticoninfo_{U} BEGIN DELETE FROM tbl_version; END")
    if fall == "scp_bib_ausloeser_spalte": a.execute(f"CREATE TRIGGER t_spalte AFTER UPDATE OF titleName, deeplinkUri ON tbl_iconinfo_{U} BEGIN DELETE FROM tbl_version; END")
    if fall == "scp_bib_ausloeser_fremd": a.execute(f"CREATE TRIGGER t_fremd AFTER UPDATE OF titleName ON tbl_iconinfo_{U} BEGIN DELETE FROM tbl_version; END")
    # Prüfung 797 P3-2: die Titel-Liste nennt das Spiel nicht mehr, Kachel und Spielgruppe stehen noch da
    if fall.startswith("scp_bib_ohneliste"): a.execute("DELETE FROM tbl_contentinfo WHERE titleId='PPSA77001'")
    if fall == "scp_bib_ohneliste_kachel": a.execute(f"UPDATE tbl_iconinfo_{U} SET installStatus=2, dispLocation=138 WHERE titleId='CUSA77001'")   # Prüfung 798 P3-1: die Schwester-Fassung ist laut Kachel installiert, steht aber auch nicht in der Titel-Liste
    if fall == "scp_bib_ohneliste_teilt": titel("CUSA77002", "installierte PS4-Fassung", "2026-12-01 18:00:00.000", lc=L); a.execute(f"UPDATE tbl_concepticoninfo_{U} SET primaryTitleId='CUSA77002' WHERE localConceptId=?", (L,)); a.execute(f"UPDATE tbl_concepticoninfo_{V} SET primaryTitleId='CUSA77002', metaDataPath=NULL, deeplinkUri=NULL, pic0Info=NULL, icon0Info=NULL WHERE localConceptId=?", (L,)); i.execute("DELETE FROM tbl_conceptinfo WHERE val LIKE '%PPSA77001%' AND local_concept_id=?", (L,))
a.commit(); a.close(); i.commit(); i.close()
if fall in ("unbenutzt_app", "unbenutzt_ai"):   # NEU 2.1 (F-088, #3674): drei Seiten, die zu keiner Tabelle gehören
    import struct
    p = os.path.join(o, "app.db" if fall == "unbenutzt_app" else "appinfo.db"); b = bytearray(open(p, "rb").read())
    b[28:32] = struct.pack(">I", struct.unpack(">I", b[28:32])[0] + 3); open(p, "wb").write(bytes(b) + bytes(3 * struct.unpack(">H", b[16:18])[0]))
