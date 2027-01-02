# PS5 Cleanup - NEU 2.1 (F-115, 1.1.2027): Sichern auf dem echten Stand einer Konsole, Zurückholen auf derselben Konsole nach echter Neuinstallation.
# Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
#   python3 -I echt_frisch.py auspacken <frisch_alt.tar.gz> <frisch_neu.tar.gz> <Ordner>   Bäume alt/neu; neu bekommt die Kontonummer von alt
#   python3 -I echt_frisch.py rechte <Ordner>                                               neue Ordner von Sony: Rechte wie auf dem alten Stand
# Die zwei Archive liegen nur lokal (Testdateien/echt, echte Kontodaten). Der selbst gebaute Baum (frische_baum.py) kannte nicht alle Ordner von
# Sony, darum blieb F-115 unbemerkt - hier kommt jeder Ordner und jedes Recht von der echten Konsole.
import os, re, sys, tarfile
def ordner(w):
    r = {}
    for o, ds, fs in os.walk(w):
        for x in ds: p = os.path.join(o, x); r[p[len(w):]] = os.stat(p).st_mode & 0o7777
    return r
if sys.argv[1] == 'auspacken':
    z = sys.argv[4]
    for a, n in ((sys.argv[2], 'alt'), (sys.argv[3], 'neu')):
        os.makedirs(z + '/' + n); t = tarfile.open(a); rechte = []
        for m in t:
            q = z + '/' + n + m.name[1:]
            if '..' in m.name.split('/'): sys.exit('FAIL Name im Archiv')
            if m.isdir(): os.makedirs(q, exist_ok=True); rechte.append((q, m.mode))
            else:
                os.makedirs(os.path.dirname(q), exist_ok=True)
                with open(q, 'wb') as o: o.write(t.extractfile(m).read())
        for q, m in reversed(rechte): os.chmod(q, m | 0o700)
    for w in ('alt', 'neu'):
        for o in ('/mnt/usb0', '/data', '/system', '/user/data'): os.makedirs(z + '/' + w + o, exist_ok=True)
    k = [[x for x in os.listdir(z + '/' + w + '/user/home') if re.fullmatch('[0-9a-f]{8}', x)] for w in ('alt', 'neu')]
    if len(k[0]) != 1 or len(k[1]) != 1: sys.exit('FAIL je Stand genau ein Konto erwartet')
    if k[0] != k[1]:
        l = [p for p in ordner(z + '/neu') if os.path.basename(p) == k[1][0]]
        for p in sorted(l, key=len, reverse=True): os.rename(z + '/neu' + p, z + '/neu' + os.path.dirname(p) + '/' + k[0][0])
    with open(z + '/vorher.txt', 'w', encoding='utf-8') as f: f.write('\n'.join(sorted(ordner(z + '/neu'))))
    print('OK   zwei echte Stände ausgepackt (alt %d, neu %d Ordner)' % (len(ordner(z + '/alt')), len(ordner(z + '/neu'))))
    sys.exit(0)
d = sys.argv[2]; vor = set(open(d + '/vorher.txt', encoding='utf-8').read().split('\n')); neu = ordner(d + '/neu'); f = n = 0
# welche Rechte Sony dort vergibt, über alle Konten des alten Stands (savedata_prospero_meta: ein Konto 0775, zwei Konten 0700)
alt = dict((z.split('\t')[0], z.split('\t')[1].split()) for z in open(d + '/alt/_rechte.txt', encoding='utf-8').read().split('\n') if '\t' in z)
for p, m in sorted(neu.items()):
    if p in vor or not p.startswith(('/user/home/', '/user/trophy', '/user/np_uds')): continue
    n += 1; p = re.sub(r'/[0-9a-f]{8}(?=/|$)', '/<Konto>', p)
    if '%o' % m not in alt.get(p, []): f += 1; print('FAIL Ordner %s: %o, auf der echten Konsole %s' % (p, m, ' oder '.join(alt[p]) if p in alt else 'nicht da'))
if not n: f += 1; print('FAIL kein Ordner angelegt - der Test prüft nichts')
if not f: print('OK   %d von PS5 Cleanup angelegte Ordner haben dieselben Rechte wie auf der echten Konsole' % n)
sys.exit(1 if f else 0)
