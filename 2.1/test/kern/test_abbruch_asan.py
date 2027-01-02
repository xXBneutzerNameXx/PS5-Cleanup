#!/usr/bin/env python3
# PS5 Cleanup 2.0 - NEU 29.12.2026 (F-042: Absturz beim zweiten Nachschauen nach einem Abbruch): die PC-Fassung mit AddressSanitizer bedienen.
#   test_abbruch_asan.py <Programm> <Wurzel> <Arbeitsordner> <Runden> <Tasten> [Startzahl]
# Teil 1: Nachschauen an zufälliger Stelle abbrechen und neu nachschauen, auch über die Backup-Seite. Teil 2: zufällige Tasten auf allen Seiten.
# Alles auf einer Kopie des Testbaums. Bestanden, wenn AddressSanitizer nie anschlägt und das Programm nie von selbst weg ist.
import json, os, random, re, subprocess, sys, time, urllib.request
prog, wurzel, ordner, runden, tasten = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
random.seed(int(sys.argv[6]) if len(sys.argv) > 6 else 7); fehler = 0; lauf = 0
class Weg(Exception): pass
class Hg:
    def __init__(s, **umg):
        global lauf; lauf += 1; s.aus = '%s/hg_%d.txt' % (ordner, lauf)
        open(ordner + '/skript.txt', 'w').write('WARTE 3600000\n')
        u = dict(os.environ, ASAN_OPTIONS='detect_leaks=0:halt_on_error=1:exitcode=77', SDL_VIDEODRIVER='dummy', VORSCHAU_SPRACHE='de', VORSCHAU_WURZEL=wurzel, VORSCHAU_SKRIPT=ordner + '/skript.txt', RMDA='1', FAKESM='1', PLAYDEN_WEB='zu', **umg)
        s.p = subprocess.Popen([prog, ordner], cwd=ordner, stdout=open(s.aus, 'wb'), stderr=subprocess.STDOUT, env=u)
        e = time.time() + 60; m = None
        while time.time() < e and not m and s.p.poll() is None: m = re.search(rb'http://[0-9.]*:(\d+)', open(s.aus, 'rb').read()); time.sleep(.1)
        if not m: raise SystemExit('FAIL PC-Fassung startet nicht: ' + open(s.aus, 'rb').read()[-400:].decode('utf-8', 'replace'))
        s.b = 'http://127.0.0.1:' + m.group(1).decode()
        s.k = re.search(r'name="k" content="([^"]{16})"', s.holen('/', ohne=True)).group(1)
    def holen(s, p, d=None, ohne=False):
        a = s.b + p + ('' if ohne else ('&' if '?' in p else '?') + 'k=' + s.k)
        r = urllib.request.Request(a, data=json.dumps(d).encode(), headers={'Content-Type': 'application/json'}, method='POST') if d is not None else a
        for v in range(3):
            try: return urllib.request.urlopen(r, timeout=30).read().decode('utf-8', 'replace')
            except urllib.error.HTTPError as x:
                if x.code == 503 and v < 2: time.sleep(.3); continue
                raise
            except OSError:
                time.sleep(.5)
                if s.p.poll() is not None or v == 2: raise Weg()
    def zu(s): return json.loads(s.holen('/zustand?v=0'))
    def be(s, **o): s.holen('/befehl', o)
    def taste(s, t): s.be(b='taste', t=t, nr=(s.zu().get('frage') or {}).get('nr', 0))
    def ruhe(s, sek=120):
        e = time.time() + sek
        while time.time() < e:
            z = s.zu(); t = z['tv']
            if not t.get('besch') and z['seite'] != 'arbeit' and t['s'] not in ('suche', 'arbeit'): return z
            time.sleep(.03)
        raise SystemExit('FAIL keine Ruhe nach %d s: %s %s' % (sek, z['seite'], z['tv']['s']))
    def nach(s, sek=120, streng=True):   # 02.01.2027 (Gesamttest 133): Nachschauen UND darauf warten. Unter Last fing es gemessen erst 1,2 bis 1,9 s nach dem
        # Befehl an - wer nach 0,3 s "ist Ruhe?" fragt, hält die alte Übersicht für die neue und drückt die nächste Taste mitten ins Nachschauen.
        zahl = lambda: open(s.aus, 'rb').read().count(b'\nANZAHL '); n = zahl(); s.be(b='nachschauen'); e = time.time() + (20 if streng else 3)
        while time.time() < e:
            z = s.zu()
            if z['tv'].get('besch') or z['seite'] == 'arbeit' or zahl() > n: return s.ruhe(sek)
            time.sleep(.03)
        if streng: raise SystemExit('FAIL Nachschauen beginnt nicht: %s %s' % (z['seite'], z['tv']['s']))
        return s.ruhe(sek)
    def ende(s):
        if s.p.poll() is None: s.p.terminate()
        try: s.p.wait(20)
        except subprocess.TimeoutExpired: s.p.kill(); s.p.wait()
def befund(h, wo):   # Prozess ist weg: sauber beendet (Taste) oder abgestürzt?
    global fehler
    try: rc = h.p.wait(20)
    except subprocess.TimeoutExpired: rc = 'laeuft noch'
    t = open(h.aus, 'rb').read().decode('utf-8', 'replace')
    if rc == 0 and 'AddressSanitizer' not in t and 'sauber beendet' in t: return
    fehler += 1; i = t.find('ERROR: AddressSanitizer'); print('FAIL %s: Programm weg (Rückgabe %s)' % (wo, rc))
    print('\n'.join(z[:200] for z in (t[i:].split('\n')[:60] if i >= 0 else t.split('\n')[-12:])))
# Teil 0 (F-043, .44 29.12.2026 16:19): Laufwerk erst nach dem Nachschauen angesteckt - die Backup-Seite sagte weiter "kein USB-Laufwerk gefunden"
MNT = wurzel + '/mnt/'; weg = [n for n in sorted(os.listdir(MNT)) if n.startswith(('usb', 'ext'))]
for n in weg: os.rename(MNT + n, MNT + '_' + n)
def seite(h, muss, nie, was, sek=30):
    global fehler
    e = time.time() + sek; t = ''
    while time.time() < e:
        s = h.zu()['tv'].get('sp'); t = json.dumps(s, ensure_ascii=False) if s else 'Seite zu'
        if muss in t and nie not in t: print('OK   ' + was); return
        time.sleep(.2)
    fehler += 1; print('FAIL %s: %s' % (was, json.dumps({a: b for a, b in (s or {}).items() if a not in ('ber', 'kac', 'ka')}, ensure_ascii=False)[:500]))
KEIN = 'kein USB-Laufwerk und keine M.2-SSD gefunden'
try:
    h = Hg(VORSCHAU_ECHTE_LAUFWERKE='1', SICH_OHNE_BESITZER='1'); h.ruhe(); h.nach(); h.be(b='taste', t='TOUCH')
    # 30.12.2026: erst weiter, wenn die Taste wirklich verarbeitet ist (der Hinweis steht da) - unter Last kam das zweite TOUCH sonst im selben Bild an und ging verloren
    e = time.time() + 20; z = h.zu()
    while time.time() < e and 'USB-Laufwerk oder eine M.2' not in ((z.get('hinweis') or {}).get('t') or ''): time.sleep(.1); z = h.zu()
    zu = z['tv'].get('sp') is None and 'USB-Laufwerk oder eine M.2' in ((z.get('hinweis') or {}).get('t') or ''); fehler += not zu; print('%s   ohne Laufwerk geht die Backup-Seite nicht auf' % ('OK' if zu else 'FAIL'))
    os.rename(MNT + '_usb0', MNT + 'usb0'); time.sleep(.2); h.be(b='taste', t='TOUCH')
    seite(h, 'noch keine Sicherung', KEIN, 'Laufwerk nach dem Nachschauen angesteckt: die Seite findet es')
    os.rename(MNT + 'usb0', MNT + '_usb0'); seite(h, KEIN, 'noch keine Sicherung', 'Laufwerk bei offener Seite abgezogen: die Seite sagt es')
    os.rename(MNT + '_usb0', MNT + 'usb0'); seite(h, 'noch keine Sicherung', KEIN, 'wieder angesteckt: gefunden, ohne die Seite zu schließen')
    # Prüfung 776 P3-5: Seite zu, Laufwerk gegen ein anderes getauscht - der Überblick von vorhin gilt nicht mehr
    n_si = lambda: open(h.aus, 'rb').read().decode('utf-8', 'replace').count('Sicherung: 1 Ziel(e)')
    h.be(b='taste', t='KREIS'); time.sleep(.5); vor = n_si(); os.rename(MNT + 'usb0', MNT + '_usb0'); os.mkdir(MNT + 'usb0'); h.be(b='taste', t='TOUCH'); e = time.time() + 20
    while time.time() < e and n_si() == vor: time.sleep(.2)
    gut = n_si() > vor; fehler += not gut; print('%s   Seite zu, anderes USB-Laufwerk angesteckt: Überblick neu geholt (%d, vorher %d)' % ('OK' if gut else 'FAIL', n_si(), vor))
    os.rmdir(MNT + 'usb0'); os.rename(MNT + '_usb0', MNT + 'usb0')
    h.ende()
except Weg: befund(h, 'Laufwerk')
for n in weg:
    if os.path.exists(MNT + '_' + n): os.rename(MNT + '_' + n, MNT + n)
h = Hg(); h.ruhe(); t0 = time.time(); h.nach(); voll = max(.5, time.time() - t0); r = offen = 0
try:
    for r in range(runden):
        if r % 3 == 2:      # wie am 29.12. auf der .44: Backup-Seite (startet das Nachschauen selbst), Reiter wechseln, ○
            h.be(b='taste', t='TOUCH'); time.sleep(.1 + random.random() * voll); offen += h.zu()['tv'].get('sp') is not None; h.be(b='sp', a='tab', k=1)
        else: h.be(b='nachschauen')
        time.sleep(random.random() * voll); h.taste('KREIS'); h.ruhe()
        if r % 2: h.nach(streng=False); h.holen('/liste')
    print('%s   Nachschauen %d-mal abgebrochen und neu begonnen, dabei %d-mal über die Backup-Seite (ein Durchgang %.1f s)' % ('OK' if offen else 'FAIL', runden, offen, voll)); fehler += not offen
except Weg: befund(h, 'Abbruch Runde %d' % r)
h.ende()
# F-046 (.44 29.12.2026): der Speicher darf nicht mit jedem Nachschauen wachsen (Prüfliste und Größen blieben liegen, 5 bis 6 MB je Durchgang)
h = Hg(); h.ruhe()
def genau():
    h.nach(); time.sleep(.8); return int(re.findall(r'SPEICHER_GENAU (\d+)', open(h.aus, 'rb').read().decode('utf-8', 'replace'))[-1])
try:
    for i in range(4): vor = genau()
    for i in range(10): nach = genau()
    gut = nach - vor <= 512 * 1024; fehler += not gut; print('%s   zehnmal nachgeschaut: Speicher %+d KB (von %d KB)' % ('OK' if gut else 'FAIL', (nach - vor) // 1024, vor // 1024))
    # F-109 (#3792): danach bleibt nur die neue Liste im Speicher, nicht auch die vorige
    time.sleep(4); m = re.findall(r'SPEICHER_ALT_FREI (\d+) (\d+)', open(h.aus, 'rb').read().decode('utf-8', 'replace')); gut = m and int(m[-1][1]) < nach * .7; fehler += not gut
    print('%s   die vorige Liste wird frei: %s KB' % ('OK' if gut else 'FAIL', ' -> '.join(str(int(x) // 1024) for x in m[-1]) if m else 'nie'))
except Weg: befund(h, 'Speicher')
h.ende()
# F-110 (#3795: 71 MB nach dem Nachschauen, 169 MB beim Löschen): viele Einträge, einer wird gelöscht - die Daten für TV-App/Browser dürfen den Speicher nicht hochtreiben
alt_w = wurzel; wurzel = ordner + '/viel'; import shutil; shutil.copytree(alt_w, wurzel, symlinks=True)
for i in range(700):
    d = '%s/user/home/u1/savedata_prospero/PPSA4%04d' % (wurzel, i); os.makedirs(d, exist_ok=True); open(d + '/s.dat', 'wb').write(b'x' * 900)
    d = '%s/user/trophy2/nobackup/conf/NPWR4%04d_00' % (wurzel, i); os.makedirs(d, exist_ok=True); open(d + '/TROPHY.UCP', 'wb').write(b'x' * 900)
h = Hg(); h.ruhe()
try:
    h.nach(300); time.sleep(2); L = json.loads(h.holen('/liste')); i = next(i for i, x in enumerate(L['e']) if 'PPSA40003' in json.dumps(x))
    if h.zu().get('testmodus'): h.be(b='testmodus'); time.sleep(.3)
    h.be(b='wahl', i=i, fg=L['fg']); time.sleep(.5); h.be(b='auswahl_loeschen', fg=L['fg']); e = time.time() + 90; fertig = False
    while time.time() < e and not fertig:
        f = h.zu().get('frage') or {}; fertig = f.get('art') == 'fertig'
        if f.get('art') == 'wahl': time.sleep(1.7); h.be(b='antwort', nr=f['nr'], ja=True, geprueft=True)
        time.sleep(.2)
    time.sleep(.5); t = open(h.aus, 'rb').read().decode('utf-8', 'replace'); vor = int(re.findall(r'Größen fertig gezählt: Arbeitsspeicher (\d+) MB', t)[-1]); m = re.findall(r'Löschen fertig: Arbeitsspeicher (\d+) MB, Höchststand (\d+) MB', t)
    gut = fertig and m and int(m[-1][1]) - vor <= 30; fehler += not gut; print('%s   F-110: %d Einträge, einer gelöscht: %d MB nach dem Nachschauen, höchstens %s MB beim Löschen' % ('OK' if gut else 'FAIL', len(L['e']), vor, m[-1][1] if m else '?'))
except Weg: befund(h, 'viele Einträge')
h.ende(); wurzel = alt_w; shutil.rmtree(ordner + '/viel', ignore_errors=True)
# F-057 (Prüfung 786 P3-1): "Weiter zum Löschen" mit einem selbst hochgeladenen Programm in der Liste - der Arbeitsfaden fragt, ob es gesperrt ist, und nahm dafür
# den Speicher der Oberfläche. Die PC-Fassung bricht dabei sofort ab (basis.c falscher_faden).
h = Hg(); h.ruhe()
try:
    h.nach(); time.sleep(.5); L = json.loads(h.holen('/liste')); da = weiter = 0
    for i, x in enumerate(L['e']):
        if da or x.get('x') or x.get('e') or x.get('j'): continue   # gesperrt, nur einzeln, Jailbreak
        h.be(b='wahl', i=i, fg=L['fg']); time.sleep(.3); da = h.zu().get('wahl', '')[i:i + 1] == '1'
    if h.zu().get('testmodus'): h.be(b='testmodus'); time.sleep(.3)
    h.be(b='auswahl_loeschen', fg=L['fg']); e = time.time() + 20
    while time.time() < e and not weiter: z = h.zu(); weiter = z['tv']['s'] in ('best', 'frage') or bool(z.get('frage')); time.sleep(.1)
    gut = da and weiter; fehler += not gut; print('%s   F-057: "Weiter zum Löschen" mit hochgeladenen Programmen in der Liste (gewählt %d, Rückfrage %d)' % ('OK' if gut else 'FAIL', da, weiter))
except Weg: befund(h, 'Weiter zum Löschen')
h.ende(); h = Hg(ALTE_LISTE_MS='20'); n = 0; neu = 0   # F-109: alte Liste sofort frei - ein vergessener Zeiger fällt AddressSanitizer auf
T = ['HOCH', 'RUNTER', 'LINKS', 'RECHTS'] * 10 + ['X'] * 20 + ['KREIS'] * 6 + ['QUADRAT'] * 6 + ['DREIECK'] * 5 + ['L1', 'R1'] * 4 + ['L2', 'R2'] * 2 + ['OPTIONS'] * 2 + ['TOUCH'] * 5
seiten = {}
while n < tasten and fehler < 3:
    try:
        h.ruhe(); h.be(b='nachschauen')
        while n < tasten:
            z = h.zu(); s = 'Backup' if z['tv'].get('sp') is not None else z['tv']['s']; seiten[s] = seiten.get(s, 0) + 1; n += 1
            if z['tv']['s'] == 'start' and random.random() < .5: h.be(b='nachschauen')
            else: h.be(b='taste', t=random.choice(T), nr=(z.get('frage') or {}).get('nr', 0))
            time.sleep(random.choice((.01, .01, .03, .1)))
    except Weg: befund(h, 'Taste %d' % n); neu += 1; h.ende(); h = Hg(ALTE_LISTE_MS='20')
h.ende()
if not fehler: print('OK   %d zufällige Tasten, %d-mal sauber beendet und neu gestartet; Seiten: %s' % (n, neu, ', '.join('%s %d' % x for x in sorted(seiten.items(), key=lambda x: -x[1]))))
print('FEHLERZAHL %d' % fehler); sys.exit(1 if fehler else 0)
