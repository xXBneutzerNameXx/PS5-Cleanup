#!/usr/bin/env python3
# PS5 Cleanup 2.0 - NEU 29.12.2026 (E-2912-02): zwei kleine Konsolen für test_frische_ps5.c - alt mit Spielständen und Trophäen, neu frisch
# installiert mit demselben Konto (Ordner wie im Werkszustand der .44, FW 14.42: nur das Konto, /user/savedata und Sonys leere Listen).
#   frische_baum.py anlegen <Ordner>      frische_baum.py rechte <Ordner>   (Rechte der angelegten Ordner prüfen)
import os, sqlite3, sys
d = sys.argv[2]; K = '1a1a1a1a'; H = '/user/home/' + K
SQL = """CREATE TABLE savedata (id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,title_id NOT NULL, dir_name NOT NULL, main_title NOT NULL, sub_title , detail , tmp_dir_name , is_broken , user_param , blocks , free_blocks , size_kib , mtime NOT NULL, fake_broken , account_id , user_id , faked_owner , cloud_icon_url , cloud_revision , game_title_id NOT NULL, system_blocks , convert_performance , account_id_in_usb_path );
CREATE INDEX savedata_index on savedata(title_id, dir_name, user_param, size_kib, mtime, game_title_id);"""
def datei(w, p, t):
    os.makedirs(os.path.dirname(d + '/' + w + p), exist_ok=True); open(d + '/' + w + p, 'wb').write(t if isinstance(t, bytes) else t.encode())
def liste(w, art, zeilen):
    p = '%s/%s/system_data/%s/%s/db/user/savedata.db' % (d, w, art, K); os.makedirs(os.path.dirname(p)); c = sqlite3.connect(p); c.executescript(SQL); c.execute('pragma user_version=11')
    for t, n in zeilen: c.execute('insert into savedata (title_id,dir_name,main_title,mtime,game_title_id,size_kib,user_id) values (?,?,?,?,?,?,?)', (t, n, 'Spiel ' + t, '2026-12-01T10:00:00.00Z', t, 96, 0x1a1a1a1a))
    c.commit(); c.close()
if sys.argv[1] == 'anlegen':
    for w in ('alt', 'neu'):
        for o in ('/mnt/usb0', '/system', '/data', '/user/app', '/user/savedata', H + '/webkit/shell'): os.makedirs(d + '/' + w + o)
    for p, t in ((H + '/savedata_prospero/PPSA12345/sdimg_STAND1', b'S' * 5000), (H + '/savedata_prospero_meta/user/PPSA12345/STAND1_icon0.png', 'BILD'), (H + '/savedata/CUSA12345/sdimg_STAND2', b'T' * 4000),
                 (H + '/savedata/CUSA12345/STAND2.bin', 'KEY'), (H + '/savedata_meta/user/CUSA12345/STAND2_icon0.png', 'BILD4'), (H + '/trophy2/nobackup/data/NPWR11111_00/TRPTITLE.DAT', b'P' * 900),
                 (H + '/np_uds/nobackup/stats/NPWR11111_00/stats.dat', b'U' * 700), (H + '/savedata_prospero_for_cloud/sync/PPSA12345.dat', b'C' * 64), (H + '/savedata_prospero_for_cloud/auto_sync/PPSA12345_local.dat', b'A' * 64),   # F-115: Sonys Notizen zum Cloud-Abgleich (an der echten .44 bei jedem PS5-Spielstand)
                 (H + '/savedata_for_cloud/sync/CUSA12345.dat', b'D' * 64), ('/user/trophy2/nobackup/conf/NPWR11111_00/TROPHY.UCP', b'L' * 3000), ('/user/np_uds/nobackup/conf/NPWR11111_00/uds.ucp', b'M' * 800),
                 (H + '/trophy/data/sce_trop/trophy.img', b'Z' * 100), (H + '/trophy/data/sce_trop/sealedkey', 'K'), (H + '/trophy/data/sce_trop/trpsummary.dat', '{}')): datei('alt', p, t)
    liste('alt', 'savedata_prospero', [('PPSA12345', 'STAND1')]); liste('alt', 'savedata', [('CUSA12345', 'STAND2')]); liste('neu', 'savedata_prospero', []); liste('neu', 'savedata', [])
    sys.exit(0)
soll = {H + '/savedata_prospero': 0o700, H + '/savedata_prospero_meta': 0o700, H + '/savedata_prospero_meta/user': 0o700, H + '/savedata': 0o700, H + '/savedata_meta': 0o700, H + '/savedata_meta/user': 0o700,
        H + '/savedata_prospero_for_cloud': 0o700, H + '/savedata_prospero_for_cloud/sync': 0o700, H + '/savedata_prospero_for_cloud/auto_sync': 0o770, H + '/savedata_for_cloud': 0o700, H + '/savedata_for_cloud/sync': 0o700,
        H + '/trophy2': 0o770, H + '/trophy2/nobackup': 0o770, H + '/trophy2/nobackup/data': 0o770, H + '/np_uds': 0o770, H + '/np_uds/nobackup': 0o770, H + '/np_uds/nobackup/stats': 0o770,
        '/user/trophy2': 0o770, '/user/trophy2/nobackup': 0o770, '/user/trophy2/nobackup/conf': 0o770, '/user/np_uds': 0o770, '/user/np_uds/nobackup': 0o770, '/user/np_uds/nobackup/conf': 0o770}
f = 0
for p, m in sorted(soll.items()):
    q = d + '/neu' + p; ist = os.stat(q).st_mode & 0o7777 if os.path.isdir(q) else None
    if ist != m: f += 1; print('FAIL Ordner %s: %s statt %o' % (p, 'fehlt' if ist is None else '%o' % ist, m))
if os.path.exists(d + '/neu' + H + '/trophy'): f += 1; print('FAIL %s/trophy angelegt, obwohl kein PS4-Spiel zurückkommt' % H)
for art, n in (('savedata_prospero', 'STAND1'), ('savedata', 'STAND2')):
    z = sqlite3.connect('%s/neu/system_data/%s/%s/db/user/savedata.db' % (d, art, K)).execute('select dir_name from savedata').fetchall()
    if z != [(n,)]: f += 1; print('FAIL Sonys Liste %s: %s' % (art, z))
if not f: print('OK   %d fehlende Ordner von Sony mit Sonys Rechten angelegt, beide Spielstände stehen in Sonys Listen' % len(soll))
sys.exit(1 if f else 0)
