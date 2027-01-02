# PS5 Cleanup 2.1 - NEU 01.01.2027 (F-111): sehr viele Einträge durch ALLE Abläufe - nachschauen, gleich nochmal nachschauen, sichern, löschen, zurückholen -
# mit einer harten Obergrenze für den Arbeitsspeicher je Ablauf. Anlass: .44 am 01.01.2027 (1.200 Einträge zurückgeholt: 203 MB), Rückmeldungen #3795, #3714,
# #3725, #3693, #3853 (eigene Speichergrenze 150 MB hielt Nachschauen oder Sichern an). Bis dahin hat kein Test den Speicher eines ganzen Ablaufs gemessen.
# Die PC-Fassung sichert, löscht und holt hier WIRKLICH zurück (VORSCHAU_ECHT) - nur im Testbaum unter ps5c-test.
import sys, re, time, json, os, glob, hashlib
prog, baum, ordner, test_asan = sys.argv[1:5]; ORDNER = int(sys.argv[5]); GRENZE = int(sys.argv[6]); OFFEN = 15
kopf = open(test_asan, encoding='utf-8').read().split('# Teil 0 (F-043')[0]   # Klasse Hg (startet die PC-Fassung und bedient sie wie der Browser)
sys.argv = ['x', prog, baum, ordner, '1', '1']; exec(compile(kopf, 'kopf', 'exec'))
assert '/ps5c-test/' in baum
FEHLER = 0
def pruefe(ok, was):
    global FEHLER
    print(('OK   ' if ok else 'FAIL ') + was, flush=True); FEHLER += not ok
os.makedirs(ordner + '/prot', exist_ok=True)
h = Hg(VORSCHAU_ECHTE_LAUFWERKE='1', SICH_OHNE_BESITZER='1', VORSCHAU_PROTOKOLL=ordner + '/prot', SPEICHER_ZEIGEN='1')
zu = h.zu
def be(**o): h.be(**o); time.sleep(.05)
def aus(): return open(h.aus, 'rb').read().decode('utf-8', 'replace')
def warte(f, was, s=240):
    e = time.time() + s; z = zu()
    while time.time() < e:
        z = zu()
        try:
            if f(z): return z
        except (KeyError, TypeError): pass
        time.sleep(.15)
    print('FAIL', was, '- nach', s, 's nicht:', z['seite'], z['tv']['s'], (z.get('frage') or {}).get('titel'), z.get('hinweis')); h.ende(); raise SystemExit(1)
MESS, VON = [], [0]
def ablauf(name):
    t = aus(); n = [int(x) for x in re.findall(r'^SPEICHER_JETZT (\d+)$', t[VON[0]:], re.M)]; VON[0] = len(t); m = max(n or [0]); MESS.append((name, m))
    pruefe(0 < m <= GRENZE, '%s: höchstens %d MB Arbeitsspeicher (Grenze %d MB)' % (name, m, GRENZE)); return m
def stand(): n = re.findall(r'^SPEICHER_JETZT (\d+)$', aus(), re.M); return int(n[-1]) if n else 0
def ruhig(name, s=OFFEN):   # F-112: auf einer Seite, auf der nichts passiert, wächst nichts (jeder Zustand für den Browser holt und gibt etwas frei - darum der Höchststand)
    von = len(aus()); e = time.time() + s; a = stand()
    while time.time() < e: zu(); time.sleep(.25)
    m = max([int(x) for x in re.findall(r'^SPEICHER_JETZT (\d+)$', aus()[von:], re.M)] or [a]); pruefe(m - a <= 8, '%s: %d s nichts tun kostet nichts (%d -> %d MB)' % (name, s, a, m))
def nachschauen(warte_ruhe):
    h.nach(300)   # wartet erst, bis es wirklich begonnen hat (Gesamttest 133)
    if warte_ruhe: time.sleep(warte_ruhe)
def sp(): return zu()['tv'].get('sp') or {}
# 02.01.2027 (Gesamttest 133): nirgends mehr eine feste Pause statt einer Reaktion - unter Last braucht ein Befehl auch einmal 2 s
def bis(f, was, s=60):   # wartet auf die Reaktion; kein Befehl wird wiederholt - eine verlorene Antwort bleibt ein Fehler (Prüfung 811 P3-3)
    e = time.time() + s; z = zu()
    while time.time() < e:
        z = zu()
        try:
            x = f(z)
            if x: return x
        except (KeyError, TypeError, IndexError): pass
        time.sleep(.1)
    print('FAIL', was, '- nach', s, 's nicht:', z['seite'], z['tv']['s'], (z.get('frage') or {}).get('titel'), z.get('hinweis')); h.ende(); raise SystemExit(1)
def kac(z): return z['tv']['sp']['kac']
def zahl(kn): return int(re.sub(r'\D', '', (re.search(r'\((\d[\d.]*)', kn or '') or [0, '0'])[1]) or 0)
def nr(z): return (z.get('frage') or {}).get('nr')
def antw(f, pause, **o):   # beantwortet genau diese Frage, genau einmal; pause: kurz nach dem Erscheinen zählt mit Absicht keine Antwort
    time.sleep(pause); be(nr=f['nr'], **o); bis(lambda z: nr(z) != f['nr'], 'Antwort auf: %s' % f.get('titel'))
def seite_sichern(tab):   # Seite öffnen, Reiter, unter "Weiteres" alles von "Sonstiges" anhaken, Knopf drücken
    be(b='taste', t='TOUCH'); warte(lambda z: (z['tv'].get('sp') or {}).get('laden') is False, 'Seite Sichern')
    if sp().get('tab') != tab: be(b='sp', a='tab', k=tab); warte(lambda z: z['tv']['sp']['tab'] == tab and not z['tv']['sp']['laden'], 'Reiter')
    bis(lambda z: kac(z) and (tab == 1 or not z['tv'].get('besch')), 'Kacheln der Seite');   # Zurückholen: der Auftrag läuft, solange ausgewählt wird
    be(b='sp', a='kr', r=2); o = bis(lambda z: [(i + kac(z)['top'], x) for i, x in enumerate(kac(z)['z']) if x['t'] == 'Sonstiges'], 'Reiter Weiteres')[0]
    if not o[1]['h']:   # noch nichts davon angehakt
        vorher = zahl(sp().get('kn')); be(b='sp', a='kk', i=o[0], x=o[1]['x'], t=o[1]['t'], e=0, tb=tab, r=2); k = bis(lambda z: kac(z)['e'] == 1 and kac(z), 'Kachel Sonstiges offen')
        be(b='sp', a='kq', x=k['fx'], e=1, tb=tab, r=2); bis(lambda z: zahl(z['tv']['sp'].get('kn')) >= vorher + ORDNER, 'alle Ordner angehakt')
    ruhig('Seite Sichern & Wiederherstellen, Reiter %d' % tab); kn = sp().get('kn') or ''; print('Knopf:', kn); be(b='klick', wo='si', i=1); return zahl(kn)
def weiter(z):   # alle Ergebnisseiten verlassen, nie "neu starten" (am PC bleibt das Programm dabei an)
    e = time.time() + 60
    while time.time() < e:
        f = zu().get('frage')
        if not f: time.sleep(1); f = zu().get('frage')
        if not f: h.ruhe(300); return
        be(b='ende', nr=f['nr'], a='beenden') if f.get('art') == 'fertig' else be(b='ok' if f.get('art') == 'fehler' else 'antwort', nr=f['nr'], ja=False); time.sleep(.8)
    pruefe(False, 'Ergebnisseite verlassen: %s' % (zu().get('frage') or {}).get('titel'))
def dateien(): return {p[len(baum):]: hashlib.sha256(open(p, 'rb').read()).hexdigest() for p in glob.glob(baum + '/user/data/Eigener Ordner*/**/*', recursive=True) if os.path.isfile(p)}
VORHER = dateien(); pruefe(len(VORHER) == ORDNER * 4, 'Testbaum: %d Ordner mit %d Dateien' % (ORDNER, len(VORHER)))
h.ruhe(); nachschauen(0); ablauf('Nachschauen'); nachschauen(5); ablauf('gleich nochmal Nachschauen')
L = json.loads(h.holen('/liste')); print('Einträge:', len(L['e'])); pruefe(len(L['e']) > ORDNER * 2, 'mehr als %d Einträge in der Liste' % (ORDNER * 2))
if zu().get('testmodus'): be(b='testmodus'); time.sleep(.8)
ablauf('Liste im Browser'); ruhig('Liste')
# sichern
n = seite_sichern(0); z = warte(lambda z: z.get('frage') or z['tv']['s'] == 'rm', 'Frage vor dem Sichern', 120)
if z.get('frage'): antw(z['frage'], 1.5, b='antwort', ja=False)   # "Wohin soll die Sicherung?": USB
e = time.time() + 300
while time.time() < e and 'Sicherung fertig' not in aus()[VON[0]:]: time.sleep(.3)
m = re.search(r'Sicherung fertig – ([\d.]+) Einträge gesichert', aus()[VON[0]:]); pruefe(bool(m) and int(m[1].replace('.', '')) == n and n >= ORDNER, 'gesichert: %s von %d' % (m and m[1], n))
time.sleep(1); ablauf('Sichern')
f = zu().get('frage')
if f: antw(f, .5, b='antwort', ja=False)
for _ in range(3):
    w = zu()['tv']['s']
    if w in ('rm', 'sp'): be(b='taste', t='KREIS'); bis(lambda z: z['tv']['s'] != w, 'Seite %s verlassen' % w)
# löschen: genau die Testordner
L = json.loads(h.holen('/liste')); T = {i for i, x in enumerate(L['e']) if x.get('n', '').startswith('Eigener Ordner')}; fg = L['fg']
def an(): return {i for i, c in enumerate(zu()['wahl']) if c == '1'}
be(b='bereich', fg=fg, k=5); bis(lambda z: T <= {i for i, c in enumerate(z['wahl']) if c == '1'}, 'Bereich Sonstiges angehakt'); time.sleep(1); zuviel = an() - T
for i in sorted(zuviel): be(b='wahl', fg=fg, i=i); time.sleep(.1)
e = time.time() + 30
while time.time() < e and an() != T: time.sleep(.2)
a = an(); pruefe(a == T and len(T) == ORDNER, 'angehakt: genau die %d Testordner (%d)' % (len(T), len(a)))
if a != T: print('zu viel', [L['e'][i].get('n') for i in sorted(a - T)[:5]], 'fehlt', [L['e'][i].get('n') for i in sorted(T - a)[:5]]); h.ende(); raise SystemExit(1)
be(b='auswahl_loeschen', fg=fg); z = warte(lambda z: z.get('frage'), 'Frage vor dem Löschen', 60); ablauf('Frage öffnen')
ruhig('Frage "Endgültig löschen?"'); ablauf('Frage offen')   # F-112: 3,5 MB je Sekunde
e = time.time() + 400; gesehen = set()
while time.time() < e:
    z = zu(); f = z.get('frage') or {}
    if f.get('art') == 'fertig': break
    if f and f['nr'] not in gesehen: gesehen.add(f['nr']); print('Frage:', f.get('titel'), '|', f.get('sub')); antw(f, 4, b='antwort', ja=True, geprueft=True)
    time.sleep(.15)
time.sleep(1)
pruefe(not glob.glob(baum + '/user/data/Eigener Ordner*'), 'alle Testordner gelöscht'); ablauf('Löschen'); ruhig('Ergebnisseite')
weiter(z)
# zurückholen
nachschauen(5); ablauf('Nachschauen nach dem Löschen')
n2 = seite_sichern(1); z = warte(lambda z: (z.get('frage') or {}).get('titel') == 'Zurückgeholt', 'Zurückholen fertig', 400); time.sleep(1)
print('zurückgeholt:', re.findall(r'Zurückgeholt – ([^\n]*)', aus())[-1:]); pruefe(dateien() == VORHER, 'alle %d Dateien zurück, Inhalt gleich' % len(VORHER)); ablauf('Zurückholen')
weiter(z); nachschauen(6); ablauf('Nachschauen nach dem Zurückholen')
t = aus(); pruefe('SICHERHEITSSTOPP' not in t and 'kein Arbeitsspeicher' not in t, 'nie von der eigenen Speichergrenze angehalten'); h.ende()
print('Höchststände:', ' | '.join('%s %d MB' % x for x in MESS)); print('FERTIG', FEHLER, 'Fehler'); raise SystemExit(1 if FEHLER else 0)
