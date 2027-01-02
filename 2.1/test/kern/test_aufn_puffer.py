# PS5 Cleanup 2.1 - NEU 02.01.2027 (F-147): Sony antwortet und räumt Begleitdatei und Ordner erst kurz danach weg - kein falscher Fehler, nichts bleibt liegen.
# Anlass: .44 am 02.01.2027, 3 von 1.775 Aufnahmen "konnte nicht ganz gelöscht werden", obwohl sie weg waren. da_Chris86: "Puffer muss da sein".
#   test_aufn_puffer.py <Programm> <Wurzel> <Arbeitsordner> <test_abbruch_asan.py> <Anzahl> mit|ohne   (ohne: der Puffer fehlt, nur der Blick auf verschwundene Ordner schützt)
import sys, time, json, os, glob, re
prog, baum, ordner, test_asan = sys.argv[1:5]; N = int(sys.argv[5]); ART = sys.argv[6]
kopf = open(test_asan, encoding='utf-8').read().split('# Teil 0 (F-043')[0]
sys.argv = ['x', prog, baum, ordner, '1', '1']; exec(compile(kopf, 'kopf', 'exec')); assert '/ps5c-test/' in baum
FEHLER = 0
def pruefe(ok, was):
    global FEHLER
    print(('OK   ' if ok else 'FAIL ') + ART + ' Puffer: ' + was, flush=True); FEHLER += not ok
A = baum + '/user/av_contents'
for i in range(N):
    p = f'/photo/NPXS40087/PPSA6{i % 5:04d}/{i if i % 5 < 3 else i // 20:03x}'; x = f'20261201_{i:06d}_{i:08d}'
    os.makedirs(A + p, exist_ok=True); os.makedirs(A + '/thumbnails' + p, exist_ok=True)
    for e in ('.png', '.dat', '.meta', '.ext'): open(A + p + '/' + x + e, 'wb').write(b'x' * 50)
    open(A + '/thumbnails' + p + '/' + x + '.png.jpeg', 'wb').write(b'x' * 50)
os.makedirs(ordner + '/prot_' + ART, exist_ok=True); U = dict(MEDIEN='ok', MEDIEN_NACH_US='2500'); U.update({'MEDIEN_OHNE_PUFFER': '1'} if ART == 'ohne' else {})
h = Hg(VORSCHAU_ECHTE_LAUFWERKE='1', SICH_OHNE_BESITZER='1', VORSCHAU_PROTOKOLL=ordner + '/prot_' + ART, **U); zu = h.zu
def bis(f, was, s=120):
    e = time.time() + s
    while time.time() < e:
        z = zu()
        try:
            x = f(z)
            if x: return x
        except (KeyError, TypeError, IndexError): pass
        time.sleep(.1)
    print('FAIL', was, 'nicht nach', s, 's:', z['seite'], (z.get('frage') or {}).get('titel')); h.ende(); raise SystemExit(1)
h.ruhe(); h.nach(300); L = json.loads(h.holen('/liste')); T = [i for i, x in enumerate(L['e']) if 'PPSA6' in json.dumps(x) and x['k'] == 4]
pruefe(len(T) == N, '%d Aufnahmen in der Liste' % len(T))
if zu().get('testmodus'): h.be(b='testmodus'); time.sleep(.8)
an = lambda z: {i for i, c in enumerate(z['wahl']) if c != '0'}
for j, i in enumerate(T):
    h.be(b='wahl', fg=L['fg'], i=i)
    if j % 25 == 24: bis(lambda z: len(an(z)) >= j + 1, '%d angehakt' % (j + 1))
bis(lambda z: set(T) <= an(z), 'alle angehakt'); h.be(b='auswahl_loeschen', fg=L['fg']); q = bis(lambda z: z.get('frage'), 'Frage'); gesehen = set(); t0 = time.time()
while q.get('art') != 'fertig':
    if q and q['nr'] not in gesehen: gesehen.add(q['nr']); time.sleep(4); h.be(b='antwort', nr=q['nr'], ja=True, geprueft=True)
    time.sleep(.2); q = zu().get('frage') or {}
    if time.time() - t0 > 240: print('FAIL Löschen dauert zu lange'); break
time.sleep(1); h.ende(); aus = open(h.aus, 'rb').read().decode('utf-8', 'replace') + ''.join(open(f, encoding='utf-8', errors='replace').read() for f in glob.glob(ordner + '/prot_' + ART + '/*'))
schlecht = sorted(set(re.findall(r'[^\n]*(?:konnte nicht gelesen werden|FEHLER  |nicht ganz gelöscht|ließ sich nicht|bleibt   )[^\n]*', aus)))
pruefe(not schlecht, 'kein falscher Fehler (%d)%s' % (len(schlecht), ''.join('\n       ' + s[:200] for s in schlecht[:3])))
pruefe(not glob.glob(A + '/photo/NPXS40087/PPSA6*/*/*') and not glob.glob(A + '/thumbnails/photo/NPXS40087/PPSA6*/*/*'), 'alle Dateien weg'); rest = glob.glob(A + '/photo/NPXS40087/PPSA6*') + glob.glob(A + '/thumbnails/photo/NPXS40087/PPSA6*'); pruefe(not rest, 'keine leeren Ordner übrig (%d)' % len(rest))
pruefe('alles Ausgewählte ist gelöscht' in (q.get('kopf') or ''), 'am Ende steht: ' + (q.get('kopf') or '?')[:90])
print('Ergebnis:', (q.get('kopf') or '')[:120], '| %.0f s' % (time.time() - t0)); raise SystemExit(1 if FEHLER else 0)
