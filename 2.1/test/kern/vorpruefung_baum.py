# Testlisten fuer die Fruehwarnung: gut = alles da; je Fall eine Abweichung. Erfundene Kennungen, erfundenes Konto.
import sqlite3, sys, os
K = '1122334455'
def bau(o, fall):
    os.makedirs(o, exist_ok=True)
    def neu(n, *sql):
        p = os.path.join(o, n)
        if os.path.exists(p): os.remove(p)
        h = sqlite3.connect(p)
        for s in sql: h.execute(s)
        h.commit(); h.close()
    app = ['CREATE TABLE tbl_contentinfo(titleId%s TEXT, localConceptId INTEGER, contentLocation INTEGER)' % ('Neu' if fall == 'spalte' else ''),
           'CREATE TABLE tbl_iconinfo_%s(titleId TEXT, x INTEGER)' % K, 'CREATE TABLE tbl_version(v INTEGER)']
    if fall != 'tabelle': app.append('CREATE TABLE tbl_conceptmetadata(localConceptId INTEGER)')
    if fall == 'zweikonten': app.append('CREATE TABLE tbl_iconinfo_%s(titleId TEXT, x INTEGER)' % '2233445566')
    if fall == 'fremd': app += ['CREATE TABLE tbl_neu_%s(a INTEGER, b TEXT)' % K, "INSERT INTO tbl_neu_%s VALUES(1, 'x/PPSA99001/y')" % K]
    if fall == 'fremdleer': app += ['CREATE TABLE tbl_neu_%s(a INTEGER, b TEXT)' % K, "INSERT INTO tbl_neu_%s VALUES(1, 'nichts')" % K]
    if fall == 'ausloeser': app.append('CREATE TRIGGER fremd_%s AFTER DELETE ON tbl_contentinfo BEGIN SELECT 1; END' % K)
    if fall == 'kstuff': app.append('CREATE TRIGGER trig_insert_drm_tbl_iconinfo_%s AFTER INSERT ON tbl_iconinfo_%s BEGIN SELECT 1; END' % (K, K))
    neu('app.db', *app)
    neu('appinfo.db', 'CREATE TABLE tbl_appinfo(titleId TEXT, key TEXT, val TEXT)', 'CREATE TABLE tbl_conceptinfo(local_concept_id INTEGER, key TEXT, val TEXT)')
for f in sys.argv[2:]: bau(os.path.join(sys.argv[1], f), f)
