#!/usr/bin/env python3
# NEU 2.1 (F-082, F-081): Kachel eines Titels austragen, den das Konto kennt (gekauft oder gespielt) - danach muss alles so aussehen, wie Sony es nach
# seinem eigenen Deinstallieren hinterlässt: der Eintrag der Bibliothek bleibt, die Angaben dieser Konsole sind leer (Maßstab: 566 Einträge der .44).
# Aufruf: kachel_db_bib.py <vorher> <nachher> <kennung>      Ausgabe "GLEICH ..." oder "ANDERS ..." je Prüfung. Nur Zahlen und Spaltennamen, nie Werte.
import sqlite3, sys
v, n, T = sys.argv[1:4]
ICON = {"lastAccessTime": None, "lastAccessIndex": 0, "lastPlayedIndex": None, "lastPlayedDateOnConsole": None, "playedTimeOnConsole": None, "installedDate": None,
        "installStatus": 0, "deeplinkUri": None, "lastLaunchMethod": 0, "emsPushedFlag": None}
GRUPPE = {"lastAccessIndex": None, "lastPlayedDateOnConsole": None, "promoteTime": None, "deeplinkUri": None, "metaDataPath": None, "icon0Info": None, "pic0Info": None, "snd0Info": None}
def lies(p):
    c = sqlite3.connect(f"file:{p}?mode=ro", uri=True); o = {}
    for (t,) in c.execute("select name from sqlite_master where type='table' and name not like 'sqlite_%'").fetchall():
        sp = [r[1] for r in c.execute(f"pragma table_info('{t}')")]
        o[t] = (sp, {r[0]: dict(zip(sp, r[1:])) for r in c.execute(f'select rowid,* from "{t}"')})
    return o, sorted(map(str, c.execute("select type,name,sql from sqlite_master"))), c.execute("pragma integrity_check").fetchall(), c.execute("pragma foreign_key_check").fetchall()
gut = True
def sag(ok, was):
    global gut; gut = gut and ok; print("GLEICH" if ok else "ANDERS", was)
A, As, _, _ = lies(v + "/app.db"); B, Bs, Bi, Bf = lies(n + "/app.db"); I, Is, _, _ = lies(v + "/appinfo.db"); J, Js, Ji, Jf = lies(n + "/appinfo.db")
lc = next((r["localConceptId"] for r in A["tbl_contentinfo"][1].values() if r["titleId"] == T), None)
if lc is None:   # Prüfung 797 P3-2: steht nicht mehr in der Titel-Liste - die Gruppe der Kachel, außer ein installierter Titel benutzt sie
    lc = next((r["localConceptId"] for t in A if t.startswith("tbl_iconinfo_") for r in A[t][1].values() if r["titleId"] == T), None)
    if any(r["localConceptId"] == lc for r in A["tbl_contentinfo"][1].values()): lc = "-"
sag(As == Bs and Is == Js and Bi == [("ok",)] and Ji == [("ok",)] and not Bf and not Jf, "Aufbau gleich, beide Dateien heil")
bleibt = weg = 0; falsch = []
for t, (sp, zeilen) in A.items():
    for rid, z in zeilen.items():
        d = B[t][1].get(rid)
        if t.startswith("tbl_iconinfo_") and z["titleId"] == T:
            if z.get("utmTitleName") or z.get("entSkuId"):
                soll = dict(z); soll.update({k: w for k, w in ICON.items() if k in z}); soll["dispLocation"] = (z["dispLocation"] or 0) & ~128
                if "recentActivityDatePlayedOrInstalled" in z: soll["recentActivityDatePlayedOrInstalled"] = z["lastPlayedDate"]
                bleibt += 1
            else: soll = None; weg += 1
        elif t.startswith("tbl_concepticoninfo_") and (z["localConceptId"] == lc or z["primaryTitleId"] == T):
            if z.get("ucmConceptName"):
                soll = dict(z); bleibt += 1
                if z["localConceptId"] == lc: soll.update({k: w for k, w in GRUPPE.items() if k in z})
            else: soll = None; weg += 1
        elif (t == "tbl_contentinfo" and z["titleId"] == T) or (t == "tbl_conceptmetadata" and z["localConceptId"] == lc): soll = None; weg += 1
        elif t.startswith("tbl_group_") and z["itemId"] == T: soll = None; weg += 1
        elif t.startswith("tbl_info_") and z["key"] == "nsx_content_flag_" + T: soll = None; weg += 1
        else: soll = z
        if d != soll: falsch.append(t[:22] + ": " + ("fehlt" if d is None else "noch da" if soll is None else ",".join(k for k in soll if soll[k] != d[k])))
    if set(B[t][1]) - set(zeilen): falsch.append(t[:22] + ": neue Zeilen")
sag(not falsch, f"app.db: {bleibt} Einträge der Bibliothek wie nach Sonys Deinstallieren, {weg} Zeilen weg, alles andere Byte für Byte gleich" + (" - " + "; ".join(falsch[:6]) if falsch else ""))
f2 = []; weg = 0
for t, (sp, zeilen) in I.items():
    for rid, z in zeilen.items():
        ab = (t == "tbl_appinfo" and z["titleId"] == T) or (t == "tbl_conceptinfo" and z["local_concept_id"] == lc); weg += ab
        if J[t][1].get(rid) != (None if ab else z): f2.append(t)
sag(not f2, f"appinfo.db: {weg} Zeilen weg, alles andere gleich" + (" - " + str(set(f2)) if f2 else ""))
sys.exit(0 if gut else 1)
