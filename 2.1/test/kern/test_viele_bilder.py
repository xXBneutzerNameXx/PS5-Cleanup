# PS5 Cleanup 2.1 - NEU 02.01.2027 (F-143): sehr viele Aufnahmen MIT Vorschaubild auf einmal löschen - der Arbeitsspeicher des ganzen Programms darf dabei nicht wachsen.
# Anlass: .44 am 02.01.2027 18:45, 1.834 Aufnahmen, 133 -> 260 MB. test_viele.py sah das nicht: seine Aufnahmen hatten kein Vorschaubild, und es misst nur den
# eigenen Speicherzähler, nicht die Bilder. Hier zählt, was das System dem Programm wirklich gegeben hat (RssAnon).
#   test_viele_bilder.py <Programm> <Wurzel> <Arbeitsordner> <test_abbruch_asan.py> <Anzahl> <erlaubter Zuwachs MB>
import sys, re, time, json, os, glob
prog, baum, ordner, test_asan = sys.argv[1:5]; N = int(sys.argv[5]); ERLAUBT = int(sys.argv[6])
kopf = open(test_asan, encoding='utf-8').read().split('# Teil 0 (F-043')[0]
sys.argv = ['x', prog, baum, ordner, '1', '1']; exec(compile(kopf, 'kopf', 'exec'))
assert '/ps5c-test/' in baum
FEHLER = 0
def pruefe(ok, was):
    global FEHLER
    print(('OK   ' if ok else 'FAIL ') + was, flush=True); FEHLER += not ok
os.makedirs(ordner + '/prot', exist_ok=True)
h = Hg(VORSCHAU_ECHTE_LAUFWERKE='1', SICH_OHNE_BESITZER='1', VORSCHAU_PROTOKOLL=ordner + '/prot', MEDIEN='ok', SPEICHER_ZEIGEN='1', MEDIEN_MS='20'); zu = h.zu
def mb(): return int(re.search(r'RssAnon:\s+(\d+)', open('/proc/%d/status' % h.p.pid).read())[1]) // 1024
def bis(f, was, s=90):
    e = time.time() + s; z = zu()
    while time.time() < e:
        z = zu()
        try:
            x = f(z)
            if x: return x
        except (KeyError, TypeError, IndexError): pass
        time.sleep(.1)
    print('FAIL', was, '- nach', s, 's nicht:', z['seite'], z['tv']['s'], (z.get('frage') or {}).get('titel')); h.ende(); raise SystemExit(1)
DA = lambda: glob.glob(baum + '/user/av_contents/photo/NPXS40087/PPSA7*/*/*.png')
pruefe(len(DA()) == N, 'Testbaum: %d Aufnahmen mit Vorschaubild' % N)
h.ruhe(); h.nach(300); L = json.loads(h.holen('/liste')); T = [i for i, x in enumerate(L['e']) if x.get('i', '').startswith('AUF') and 'PPSA7' in json.dumps(x)]
pruefe(len(T) == N, 'in der Liste: %d Aufnahmen' % len(T))
if zu().get('testmodus'): h.be(b='testmodus'); time.sleep(.8)
an = lambda z: {i for i, c in enumerate(z['wahl']) if c != '0'}
for j, i in enumerate(T):   # einzeln, wie ein Nutzer - Aufnahmen sind endgültig weg, ein Bereichshaken nimmt sie nicht mit
    h.be(b='wahl', fg=L['fg'], i=i)
    if j % 25 == 24: bis(lambda z: len(an(z)) >= j + 1, '%d angehakt' % (j + 1))
bis(lambda z: set(T) <= an(z), 'alle Aufnahmen angehakt'); time.sleep(2); vorher = mb()
h.be(b='auswahl_loeschen', fg=L['fg']); f = bis(lambda z: z.get('frage'), 'Frage vor dem Löschen')
# so lange zusehen, bis der Speicher 6 s lang nicht mehr wächst (höchstens 3 Minuten) - hier holte die 2.1 alle Bilder
hoch = mb(); ruhig = time.time(); e = time.time() + 180
while time.time() < e and time.time() - ruhig < 6:
    zu(); m = mb()
    if m > hoch: hoch = m; ruhig = time.time()
    time.sleep(.1)
pruefe(hoch - vorher <= 18, 'Frage offen, %d Aufnahmen gewählt: %d -> höchstens %d MB (erlaubt +18: nur die nächsten 24 Bilder, Prüfung 827 Nr. 5)' % (len(T), vorher, hoch))
fest = L['e'][T[0]]['i']; hoch = mb(); bilder = ohne = 0; gesehen = set(); reihe = []
h.be(b='antwort', nr=f['nr'], ja=True, geprueft=True); time.sleep(.2); e = time.time() + 400
while time.time() < e:
    z = zu(); q = z.get('frage') or {}; hoch = max(hoch, mb())
    nr = (z.get('arbeit') or {}).get('nr') or 0
    if nr >= len(reihe) * 100: reihe.append(mb())
    if q.get('art') == 'fertig': break
    if q and q['nr'] not in gesehen: gesehen.add(q['nr']); time.sleep(4); h.be(b='antwort', nr=q['nr'], ja=True, geprueft=True)
    for r in (z.get('arbeit') or {}).get('zeilen') or []:   # die Zeilen auf dem Bildschirm zeigen weiter ihre Bilder
        if r.get('i', '').startswith('AUF') and r['i'] not in gesehen and r.get('z') == 0:
            gesehen.add(r['i'])
            try: bilder += h.holen('/bild?id=' + r['i']).startswith('\ufffd\ufffd')
            except Exception: ohne += 1
    time.sleep(.05)
pruefe(hoch - vorher <= ERLAUBT, 'beim Löschen: %d -> höchstens %d MB (erlaubt +%d)' % (vorher, hoch, ERLAUBT)); print('Zähler des Programms am Ende: %s MB' % (re.findall(r'^SPEICHER_JETZT (\d+)$', open(h.aus, 'rb').read().decode('utf-8', 'replace'), re.M) or ['?'])[-1]); print('Zeilen mit Bild:', bilder, 'ohne:', ohne, '| MB je 100 gelöschte:', reihe)
pruefe(bilder > 0 and ohne <= max(2, bilder // 4), 'die laufenden Zeilen zeigen weiter ihr Bild'); time.sleep(1); pruefe(not DA(), 'alle Aufnahmen gelöscht')
h.ende(); print('FERTIG', FEHLER, 'Fehler'); raise SystemExit(1 if FEHLER else 0)
