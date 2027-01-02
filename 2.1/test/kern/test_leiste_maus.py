# NEU 2.0 (Prüfung 751 Nr. 5): die Maus-Logik der Browser-Seite wirklich ausführen (Chromium wie browser_tv.py) - Bildlaufleiste der Übersicht:
# Prüfung 750 Nr. 11 (erst ab 3 px senden, Loslassen beendet, posJ <= 1), Nr. 6 (alter Zeilenklick über die Leiste), 751 Nr. 4 (pointercancel).
# Daten: Übersicht aus der Szene seiten_de (ref_3), Kacheln vervielfacht, damit die Leiste erscheint. Befehle (/befehl) werden abgefangen.
# Aufruf (lauf_browser_tv.sh): test_leiste_maus.py <szenenordner seiten_de> <app-ordner>
import sys, os, json, threading, http.server, copy
from playwright.sync_api import sync_playwright
SZ, APP = sys.argv[1:3]
D = {'dv0.ttf': '../probelauf/fremd/DejaVuSans.ttf', 'dv1.ttf': '../probelauf/fremd/DejaVuSans-Bold.ttf', 'inter0.otf': 'bilder_11/Inter-Medium.ttf', 'inter1.otf': 'bilder_11/Inter-Bold.otf',
     'inter2.otf': 'bilder_11/Inter-SemiBold.otf', 'inter3.otf': 'bilder_11/Inter-ExtraBold.otf', 'hg.png': 'bilder_11/hintergrund.png', 'banner.jpg': 'bilder_11/banner.jpg',
     'logo.png': 'bilder_11/logo_schrift_36.png', 'sprachen.json': '../sprachen/sprachen_web.json'}
z0 = json.load(open(SZ + '/ref_3_z.json', encoding='utf-8')); l0 = json.load(open(SZ + '/ref_3_l.json', encoding='utf-8'))
t0 = l0['reiter'][0]['t']; viele = []
for i in range(7):
    for t in t0: u = copy.deepcopy(t); u['id'] = '%s_%d' % (t['id'], i); viele.append(u)
l0['reiter'][0]['t'] = viele; z0['tv']['rr'] = 0; z0['tv']['rf'] = viele[0]['id']
AKT = {'z': json.dumps(z0).encode(), 'l': json.dumps(l0).encode()}
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def senden(self, st, typ, b):
        self.send_response(st); self.send_header('Content-Type', typ); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        p = self.path.split('?')[0]
        if p == '/': return self.senden(200, 'text/html; charset=utf-8', open(os.path.join(APP, 'fern_seite.html'), 'rb').read())
        if p.startswith('/d/') and p[3:] in D: return self.senden(200, 'application/octet-stream', open(os.path.join(APP, D[p[3:]]), 'rb').read())
        if p == '/zustand':
            if 'v=0' not in self.path: import time; time.sleep(2)
            return self.senden(200, 'application/json', AKT['z'])
        if p == '/liste': return self.senden(200, 'application/json', AKT['l'])
        self.senden(404, 'text/plain', b'')
class S(http.server.ThreadingHTTPServer):
    def handle_error(self, request, client_address): pass
srv = S(('127.0.0.1', 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
URL = 'http://127.0.0.1:%d/' % srv.server_address[1]
BEF = []; FEHLER = 0
def pruef(name, ok, info=''):
    global FEHLER
    print(('OK   ' if ok else 'FAIL ') + 'leiste_maus: ' + name + ((' (' + info + ')') if info else ''))
    if not ok: FEHLER += 1
def abfangen(route):
    try: BEF.append(json.loads(route.request.post_data or '{}'))
    except Exception: BEF.append({'?': route.request.post_data})
    route.fulfill(status=200, content_type='application/json', body='{}')
MASS = """() => { const g = document.getElementById('l-kach'), d = g.querySelector('.ldau'), s = g.querySelector('.lsp'), r = g.getBoundingClientRect(),
  a = d.getBoundingClientRect(), b = s.getBoundingClientRect(); return { x: r.left + r.width / 2, top: b.top, bot: b.bottom, dt: a.top, db: a.bottom }; }"""
PE = "(art, el, x, y) => el.dispatchEvent(new PointerEvent(art, { bubbles: true, cancelable: true, clientX: x, clientY: y, button: 0, buttons: art === 'pointerup' ? 0 : 1, pointerId: 7, isPrimary: true, pointerType: 'mouse' }))"
ABBRUCH = "() => { const p = " + PE + """, g = document.getElementById('l-kach'), r = g.getBoundingClientRect(); p('pointerdown', g, r.left + r.width / 2, r.bottom - 3);
  const an = g.classList.contains('zug'); window.dispatchEvent(new PointerEvent('pointercancel', { pointerId: 7, bubbles: true }));
  const g2 = document.getElementById('l-kach'); return [an, !!g2 && g2.classList.contains('zug')]; }"""
# Zeilenklick: Druck auf die markierte Kachel (Befehl "auf"); zwischen = was zwischen Drücken und Loslassen passiert
KLICK = "(zwischen) => { const p = " + PE + """, k = document.querySelector('#k-roll .k[data-a]'), kr = k.getBoundingClientRect(), kx = kr.left + kr.width / 2, ky = kr.top + kr.height / 2;
  p('pointerdown', k, kx, ky);
  if (zwischen === 'leiste') { const g = document.getElementById('l-kach'), d = g.querySelector('.ldau').getBoundingClientRect(); p('pointerdown', g, d.left + d.width / 2, d.top + d.height / 2); }
  if (zwischen === 'aussen') window.dispatchEvent(new PointerEvent('pointerup', { bubbles: true, clientX: 5, clientY: 5, button: 0, pointerId: 7 }));
  const k2 = document.elementFromPoint(kx, ky); p('pointerup', k2 || k, kx, ky); return JSON.parse(k.dataset.a); }"""
def laden(pg):
    pg.goto(URL); pg.wait_for_selector('#l-kach .ldau', timeout=20000); pg.wait_for_timeout(400)
def gleich(b, a): return b.get('b') == a.get('b') and b.get('a') == a.get('a') and b.get('id') == a.get('id')
with sync_playwright() as pw:
    br = pw.chromium.launch(); pg = br.new_page(viewport={'width': 1920, 'height': 1080}); pg.route('**/befehl*', abfangen); laden(pg)
    m = pg.evaluate(MASS); cy = (m['dt'] + m['db']) / 2; W = lambda: pg.wait_for_timeout(300)
    BEF.clear(); pg.mouse.move(m['x'], cy); pg.mouse.down(); pg.mouse.up(); W()
    pruef('Klick auf den Schieber ohne Bewegung sendet nichts (750 Nr. 11)', not BEF, str(BEF))
    BEF.clear(); pg.mouse.move(m['x'], cy); pg.mouse.down(); pg.mouse.move(m['x'], cy + 2); W(); n2 = len(BEF); pg.mouse.up(); W()
    pruef('2 px gezogen: nichts gesendet, auch nicht beim Loslassen (Schwelle 3 px, 750 Nr. 11)', n2 == 0 and not BEF, str(BEF))
    BEF.clear(); pg.mouse.move(m['x'], cy); pg.mouse.down(); pg.mouse.move(m['x'], m['bot'] - 3, steps=8); W(); nz = len(BEF); pg.mouse.up(); W()
    zug = pg.evaluate("() => document.getElementById('l-kach').classList.contains('zug')")
    pruef('Ziehen sendet schon während des Zugs (gebündelt, 60 ms)', nz >= 1, '%d Befehle' % nz)
    pruef('Ziehen setzt nur die Markierung, nie einen Haken (nur rt/fokus)', bool(BEF) and all(b.get('b') == 'rt' and b.get('a') == 'fokus' for b in BEF), str(BEF))
    pruef('je Zug jeder Befehl nur einmal', len(BEF) == len({json.dumps(b, sort_keys=True) for b in BEF}), str(BEF))
    pruef('Loslassen beendet den Zug (Klasse zug weg)', not zug)
    BEF.clear(); pg.mouse.click(m['x'], m['bot'] - 3); W()
    pruef('Klick neben den Schieber: genau ein Befehl (Markierung)', len(BEF) == 1 and BEF[0].get('a') == 'fokus', str(BEF))
    BEF.clear(); ab = pg.evaluate(ABBRUCH); W()
    pruef('pointercancel in der 60-ms-Wartezeit: kein Befehl (751 Nr. 4)', not BEF, str(BEF))
    pruef('pointercancel: Klasse zug entfernt (751 Nr. 4)', ab[0] and not ab[1], str(ab))
    BEF.clear(); ka = pg.evaluate(KLICK, ''); W()
    pruef('Gegenprobe: Drücken und Loslassen auf der Kachel öffnet sie', any(gleich(b, ka) for b in BEF), 'erwartet %s, gesendet %s' % (ka, BEF))
    BEF.clear(); ka = pg.evaluate(KLICK, 'leiste'); W()
    pruef('alter Zeilenklick gilt nach Druck auf die Leiste nicht (750 Nr. 6)', not any(gleich(b, ka) for b in BEF), str(BEF))
    BEF.clear(); ka = pg.evaluate(KLICK, 'aussen'); W()
    pruef('außerhalb losgelassen = kein Klick (750 Nr. 6)', not any(gleich(b, ka) for b in BEF), str(BEF))
    pg.close()
    z1 = json.loads(AKT['z']); z1['tv']['rf'] = viele[-1]['id']; AKT['z'] = json.dumps(z1).encode()   # letzte Kachel markiert: Bildlauf ganz unten
    pg = br.new_page(viewport={'width': 1920, 'height': 1080}); pg.route('**/befehl*', abfangen); laden(pg); m = pg.evaluate(MASS)
    pruef('ganz unten: Schieber bleibt in der Leiste (posJ <= 1, 750 Nr. 11)', m['db'] <= m['bot'] + 0.5 and m['dt'] >= m['top'] - 0.5 and m['db'] >= m['bot'] - 2, str(m))
    pg.close(); br.close()
srv.shutdown()
print('INFO leiste_maus: %d Fehler' % FEHLER)
sys.exit(min(FEHLER, 100))
