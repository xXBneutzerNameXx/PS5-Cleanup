# PS5 Cleanup - Aufnahmen beim richtigen Konto zurückholen (NEU 2.0, 28.12.2026). Aufbau und Auslöser wie Sonys av_content.db (14.23, nur die
# Spalten, um die es geht). Aufruf: aufn_konto.py <test_aufn_konto> <leerer Ordner>
import os, sqlite3, subprocess, sys
sys.stdout.reconfigure(encoding='utf-8')
PRG, ORT = sys.argv[1], sys.argv[2]
X, Y, Z = 0x1a1a1a1a, 0x3c3c3c3c, 0x5d5d5d5d
PFAD = '/av_contents/photo/NPXS40087/PPSA03530/318/20261101_174354_00830999.jxr'
KS = ['account%d' % i for i in range(1, 21)]
def db(name, konten, aufnahme=None, kontospalten=True):
    p = os.path.join(ORT, name + '.db')
    h = sqlite3.connect(p)
    h.executescript('CREATE TABLE tbl_PhotoVideo(mrid INTEGER primary key autoincrement,%s content_path TEXT, appli_title_id TEXT, optional_title_id TEXT, size INTEGER);' % (''.join(k + ' INTEGER DEFAULT 0,' for k in KS) if kontospalten else '') + '''
CREATE TABLE tbl_ExtraData(rowid INTEGER primary key autoincrement, mrid INTEGER, type INTEGER, value TEXT);
CREATE TABLE tbl_Account(rowid INTEGER primary key autoincrement, account_id INTEGER UNIQUE, position_of_account INTEGER);
CREATE TABLE tbl_ApplicationId(appli_title_id TEXT UNIQUE);
CREATE TABLE tbl_UpdateSquence(type INTEGER, sequence INTEGER);
INSERT INTO tbl_UpdateSquence VALUES(1,40);
CREATE TRIGGER trggr_insert_photovideo_application after insert ON tbl_PhotoVideo BEGIN INSERT OR IGNORE INTO tbl_ApplicationId (appli_title_id) VALUES (NEW.appli_title_id), (NEW.optional_title_id); END;
CREATE TRIGGER trggr_insert_photovideo AFTER INSERT ON tbl_PhotoVideo BEGIN UPDATE tbl_UpdateSquence SET sequence = (sequence + 1) WHERE type = 1; END;
CREATE TRIGGER trggr_update_photovideo AFTER UPDATE ON tbl_PhotoVideo BEGIN UPDATE tbl_UpdateSquence SET sequence = (sequence + 1) WHERE type = 1; END;''')
    for pos, k in konten: h.execute('INSERT INTO tbl_Account(account_id,position_of_account) VALUES(?,?)', (k, pos))
    if aufnahme:
        h.execute('INSERT INTO tbl_PhotoVideo(mrid,%s,content_path,appli_title_id,optional_title_id,size) VALUES(46,%s,?,?,?,77)' % (','.join('account%d' % a for a in aufnahme), ','.join('1' for a in aufnahme)), (PFAD, 'PPSA03530', 'PPSA03530'))
        h.execute('INSERT INTO tbl_ExtraData(mrid,type,value) VALUES(46,1,?)', ('Trophäe',))
    h.commit(); h.close()
    return p
def lauf(*a): return subprocess.run([PRG, *a], capture_output=True, encoding='utf-8')
def inhalt(p):
    h = sqlite3.connect(p); s = '\n'.join(h.iterdump()); h.close(); return s
def plaetze(p):
    h = sqlite3.connect(p); r = h.execute('SELECT %s FROM tbl_PhotoVideo WHERE content_path=?' % ','.join(KS), (PFAD,)).fetchall(); h.close()
    return [[i + 1 for i, v in enumerate(z) if v] for z in r]
def pruefe(b, t):
    print(('OK   ' if b else 'FAIL ') + t)
def sichern(name, konten, aufnahme):
    q = db(name, konten, aufnahme); r = lauf('holen', q, PFAD); f = os.path.join(ORT, name + '.sql')
    open(f, 'w', encoding='utf-8', newline='').write(r.stdout)
    return q, f, r
def ein(p, art, f): return lauf('eintragen', p, art, PFAD, f).stdout.strip()

quelle, sql, r = sichern('quelle', [(1, X), (2, Y)], [2])
pruefe(r.returncode == 0 and r.stdout.count('INSERT INTO ') == 2, 'Aufnahme-Konto Vorbedingung: Zeile und Zusatzdaten einer Aufnahme von Konto 2 geholt')
z = db('gleich', [(1, X), (2, Y)]); e = ein(z, 'aufnahme@3c3c3c3c', sql)
pruefe(e.startswith('ERGEBNIS r=0 zeilen=2') and plaetze(z) == [[2]], 'Aufnahme-Konto: gleiche Reihenfolge der Konten - Platz bleibt (%s)' % e)
z = db('getauscht', [(1, Y), (2, X)]); e = ein(z, 'aufnahme@3c3c3c3c', sql)
h = sqlite3.connect(z); extra = h.execute('SELECT count(*) FROM tbl_ExtraData WHERE mrid=46').fetchone()[0]; groesse = h.execute('SELECT size FROM tbl_PhotoVideo').fetchone()[0]; h.close()
pruefe(e.startswith('ERGEBNIS r=0 zeilen=2') and plaetze(z) == [[1]] and extra == 1 and groesse == 77, 'Aufnahme-Konto: Reihenfolge getauscht - Aufnahme steht beim richtigen Konto, Rest der Zeile unverändert (%s, Platz %s)' % (e, plaetze(z)))
z = db('getauscht_alt', [(1, Y), (2, X)]); e = ein(z, 'aufnahme', sql)
pruefe(e.startswith('ERGEBNIS r=0 zeilen=2') and plaetze(z) == [[2]], 'Aufnahme-Konto: ältere Sicherung ohne Kontoangabe - Zeile wie gesichert')
FREMD = 'kennt das Konto dieser Aufnahme nicht'
z = db('fremd', [(1, X), (2, Z)]); vor = inhalt(z); e = ein(z, 'aufnahme@3c3c3c3c', sql)
pruefe(e.startswith('ERGEBNIS r=-1 zeilen=0') and FREMD in e and inhalt(z) == vor, 'Aufnahme-Konto: Konto nicht in Sonys Liste, Platz von jemand anderem belegt - nichts geändert (%s)' % e)
z = db('frei', [(1, X)]); vor = inhalt(z); e = ein(z, 'aufnahme@3c3c3c3c', sql)
pruefe(e.startswith('ERGEBNIS r=-1 zeilen=0') and FREMD in e and inhalt(z) == vor, 'Aufnahme-Konto (763 P2-1): Konto nicht in Sonys Liste, Platz frei - nichts geändert, Sony vergibt freie Plätze neu')
z = db('ohne_liste', [(1, X)]); h = sqlite3.connect(z); h.execute('DROP TABLE tbl_Account'); h.commit(); h.close(); vor = inhalt(z); e = ein(z, 'aufnahme@3c3c3c3c', sql)
pruefe(e.startswith('ERGEBNIS r=-1') and 'nicht feststellbar' in e and inhalt(z) == vor, 'Aufnahme-Konto (763 P2-1): Konten-Liste nicht lesbar - nichts geändert (%s)' % e)
sql3 = os.path.join(ORT, 'wert3.sql'); q = db('wert3', [(1, X), (2, Y)], [2]); h = sqlite3.connect(q); h.execute('UPDATE tbl_PhotoVideo SET account2=3'); h.commit(); h.close()
open(sql3, 'w', encoding='utf-8', newline='').write(lauf('holen', q, PFAD).stdout)
z = db('wert3_ziel', [(1, Y), (2, X)]); e = ein(z, 'aufnahme@3c3c3c3c', sql3)
h = sqlite3.connect(z); w = h.execute('SELECT account1,account2 FROM tbl_PhotoVideo').fetchall(); h.close()
pruefe(e.startswith('ERGEBNIS r=0') and w == [(3, 0)], 'Aufnahme-Konto (763 P3-3): der Wert der Spalte wandert mit (%s)' % w)
z = db('fremder_ausloeser', [(1, Y), (2, X)]); h = sqlite3.connect(z); h.execute("CREATE TRIGGER boese AFTER UPDATE ON tbl_PhotoVideo BEGIN DELETE FROM tbl_ExtraData; END"); h.commit(); h.close(); vor = inhalt(z)
e = ein(z, 'aufnahme@3c3c3c3c', sql)
pruefe(e.startswith('ERGEBNIS r=-1') and inhalt(z) == vor, 'Aufnahme-Konto (763 P3-3): unbekannter Auslöser beim Umtragen - nichts geändert')
q2, sql2, r = sichern('zwei', [(1, X), (2, Y)], [1, 2])
z = db('zwei_ziel', [(1, Y), (2, X)]); e = ein(z, 'aufnahme@3c3c3c3c', sql2)
pruefe(e.startswith('ERGEBNIS r=0') and plaetze(z) == [[1, 2]], 'Aufnahme-Konto: Zeile nennt zwei Konten - nicht eindeutig, bleibt')
vor = inhalt(quelle); e = ein(quelle, 'aufnahme@3c3c3c3c', sql)
pruefe(e.startswith('ERGEBNIS r=0 zeilen=0') and inhalt(quelle) == vor, 'Aufnahme-Konto: steht schon in der Liste - nichts geändert')
for falsch in ('aufnahme@', 'aufnahme@3C3C3C3C', 'aufnahme@3c3c3c3c1', 'aufnahmen', 'aufnahme@../x'):
    z = db('falsch' + str(abs(hash(falsch))), [(1, X)]); vor = inhalt(z); e = ein(z, falsch, sql)
    pruefe(e.startswith('ERGEBNIS r=-1') and inhalt(z) == vor, 'Aufnahme-Konto: "%s" abgelehnt' % falsch)
boese = os.path.join(ORT, 'boese.sql')
open(boese, 'w', encoding='utf-8', newline='').write("UPDATE tbl_PhotoVideo SET account1=1;\n")
z = db('boese', [(1, Y), (2, X)], [2]); vor = inhalt(z); e = lauf('eintragen', z, 'aufnahme@3c3c3c3c', '/av_contents/photo/neu.jxr', boese).stdout
pruefe('r=-1' in e and inhalt(z) == vor, 'Aufnahme-Konto: UPDATE aus der Sicherung bleibt verboten')
