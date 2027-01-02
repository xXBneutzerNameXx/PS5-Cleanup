# NEU 2.0 (Abgleich 1.9 TB1/TB2/B4, 27.12.2026): Maus in der geöffneten Kachel des Browsers wie 1.9 - Klick auf Zeile, Bilderstreifen oder
# Rasterfeld markiert nur ({b:"rt",a:"zeile"}), nur das Hakenfeld hakt an ({a:"teil"}); 1.9: fern_seite.html listeZeilen ({b:"mark"} / {b:"wahl"}).
# TB1: "rtt" ist ein Fenster (rt0, rtn, rtf echte Stelle) - gesendet wird die echte Stelle; liegt die markierte Zeile nicht im Fenster, gibt es
# keinen Haken-Befehl (Knopf ✕ aus, Enter schickt nichts). Daten: Szene aufn_de (ref_1 Zeilenliste mit Streifen, ref_2 Raster der Aufnahmen).
# Aufruf (lauf_browser_tv.sh): test_rt_klick.py <szenenordner aufn_de> <app-ordner>
import sys, os, json, threading, http.server, copy
from playwright.sync_api import sync_playwright
SZ, APP = sys.argv[1:3]
D = {'dv0.ttf': '../probelauf/fremd/DejaVuSans.ttf', 'dv1.ttf': '../probelauf/fremd/DejaVuSans-Bold.ttf', 'inter0.otf': 'bilder_11/Inter-Medium.ttf', 'inter1.otf': 'bilder_11/Inter-Bold.otf',
     'inter2.otf': 'bilder_11/Inter-SemiBold.otf', 'inter3.otf': 'bilder_11/Inter-ExtraBold.otf', 'hg.png': 'bilder_11/hintergrund.png', 'banner.jpg': 'bilder_11/banner.jpg',
     'logo.png': 'bilder_11/logo_schrift_36.png', 'sprachen.json': '../sprachen/sprachen_web.json'}
def lade(n): return json.load(open(SZ + '/ref_%d_z.json' % n, encoding='utf-8')), open(SZ + '/ref_%d_l.json' % n, 'rb').read()
AKT = {}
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
    print(('OK   ' if ok else 'FAIL ') + 'rt_klick: ' + name + ((' (' + info + ')') if info else ''))
    if not ok: FEHLER += 1
def abfangen(route):
    try: BEF.append(json.loads(route.request.post_data or '{}'))
    except Exception: BEF.append({'?': route.request.post_data})
    route.fulfill(status=200, content_type='application/json', body='{}')
FL = """() => [...document.querySelectorAll('#rt-roll .k[data-a]')].map(e => { const r = e.getBoundingClientRect();
  return { a: JSON.parse(e.dataset.a), x: r.left, y: r.top, w: r.width, h: r.height, inner: !!e.parentElement.closest('#rt-roll .k[data-a]'), mit: !!e.querySelector('.k[data-a]') }; })"""
def seite(br, z, l):
    AKT['z'] = json.dumps(z).encode(); AKT['l'] = l
    pg = br.new_page(viewport={'width': 1920, 'height': 1080}); pg.route('**/befehl*', abfangen)
    pg.goto(URL); pg.wait_for_selector('#rt-roll', timeout=20000); pg.wait_for_timeout(400); return pg
def klick(pg, x, y):
    BEF.clear(); pg.mouse.click(x, y); pg.wait_for_timeout(300); return [b for b in BEF if b.get('b') == 'rt']
def arten(bs): return [b.get('a') for b in bs]
with sync_playwright() as pw:
    br = pw.chromium.launch()
    z1, l1 = lade(1)
    if not any(isinstance(r.get('aufb'), list) for r in z1['tv']['rtt']): z1['tv']['rtt'][-1]['aufb'] = ['AUB0001', 'AUB0002', 'AUB0003', 'AUB0004']   # Testbaum ohne Vorschaubilder: Streifen an der letzten Aufnahme-Zeile wie fd_reiter
    pg = seite(br, z1, l1); el = pg.evaluate(FL)
    zeilen = [e for e in el if not e['inner'] and e['mit']]; haken = [e for e in el if e['inner']]
    streifen = [e for e in el if not e['inner'] and not e['mit'] and e['h'] > 80]
    pruef('Zeilenliste: Zeilen mit eigenem Hakenfeld', len(zeilen) >= 2 and len(haken) == len(zeilen), '%d Zeilen, %d Hakenfelder' % (len(zeilen), len(haken)))
    for e in zeilen[:3]:
        b = klick(pg, e['x'] + e['w'] * 0.6, e['y'] + e['h'] / 2)
        if e['a'].get('kl') in (1, 2): pruef('Klick auf Kopf "%s" klappt nur auf/zu' % e['a'].get('n'), arten(b) == ['klapp'] and b[0].get('i') == e['a'].get('i') and b[0].get('kl') == e['a'].get('kl'), str(b))   # E-2712-17
        else: pruef('Klick auf Zeile "%s" markiert nur' % e['a'].get('n'), arten(b) == ['zeile'] and b[0].get('i') == e['a'].get('i'), str(b))
        h = next((q for q in haken if q['a'].get('i') == e['a'].get('i')), None)
        b = klick(pg, h['x'] + h['w'] / 2, h['y'] + h['h'] / 2) if h else []
        pruef('Klick auf das Hakenfeld von "%s" = Haken/Öffnen (teil)' % e['a'].get('n'), arten(b) == ['teil'] and b[0].get('i') == e['a'].get('i'), str(b))
    pruef('Bilderstreifen da', len(streifen) == 1, str(len(streifen)))
    for f in (0.3, 0.7, 0.95):
        for s in streifen:
            b = klick(pg, s['x'] + s['w'] * f, s['y'] + s['h'] / 2)
            pruef('Klick auf den Bilderstreifen (%d %%) hakt nie an' % int(f * 100), arten(b) == ['zeile'], str(b))
    pg.close()
    # Prüfung 761 P3-5: der Streifen zeigt die Bilder der markierten Aufnahmen-Zeile - ein Klick darauf darf nicht zur letzten springen
    zm = copy.deepcopy(z1); ia = [i for i, r in enumerate(zm['tv']['rtt']) if r.get('za') in (4, 5)]
    pruef('Szene aufn_de/ref_1: mehrere Aufnahmen-Zeilen', len(ia) >= 2, str(ia))
    if len(ia) >= 2:
        zm['tv']['rtf'] = ia[0]; pg = seite(br, zm, l1); el = pg.evaluate(FL); st = [e for e in el if not e['inner'] and not e['mit'] and e['h'] > 80]
        b = klick(pg, st[0]['x'] + st[0]['w'] * .3, st[0]['y'] + st[0]['h'] / 2) if st else []
        pruef('Klick auf den Bilderstreifen bleibt bei der markierten Aufnahmen-Zeile', arten(b) == ['zeile'] and b[0].get('i') == ia[0] and b[0].get('n') == zm['tv']['rtt'][ia[0]]['n'], str(b)); pg.close()
    z3, l3 = lade(3)   # E-2712-17: Kopf "Spiel" aufgeklappt - Klick auf ihn klappt zu, Klick auf einen eingerückten Teil markiert, sein Hakenfeld hakt ihn an
    rk = z3['tv']['rtt']; pruef('Szene aufn_de/ref_3: ein Kopf offen, Teile eingerückt', rk[0].get('kl') == 2 and rk[1].get('kl') == 3, str([r.get('kl') for r in rk]))
    pg = seite(br, z3, l3); el = pg.evaluate(FL); ke = [e for e in el if not e['inner'] and e['mit']]; ko = ke[0]; ki = [e for e in ke if e['a'].get('kl') == 3]
    pruef('eingerückter Teil steht weiter rechts als sein Kopf', bool(ki) and ki[0]['x'] > ko['x'] + 20 and abs(ki[0]['x'] + ki[0]['w'] - ko['x'] - ko['w']) < 2, '')
    b = klick(pg, ko['x'] + ko['w'] * 0.6, ko['y'] + ko['h'] / 2); pruef('Klick auf den offenen Kopf klappt zu', arten(b) == ['klapp'] and b[0].get('kl') == 2, str(b))
    if ki:
        b = klick(pg, ki[0]['x'] + ki[0]['w'] * 0.6, ki[0]['y'] + ki[0]['h'] / 2); pruef('Klick auf einen Teil markiert nur', arten(b) == ['zeile'] and b[0].get('kl') == 3, str(b))
        b = klick(pg, ki[0]['x'] + 32, ki[0]['y'] + ki[0]['h'] / 2); pruef('Hakenfeld eines Teils = Haken', arten(b) == ['teil'] and b[0].get('kl') == 3 and b[0].get('i') == ki[0]['a'].get('i'), str(b))
    pg.close()
    z2, l2 = lade(2)
    pruef('Szene aufn_de/ref_2 ist das Raster', bool(z2['tv'].get('rras')), str(z2['tv'].get('rras')))
    pg = seite(br, z2, l2); el = pg.evaluate(FL)
    felder = [e for e in el if not e['inner'] and e['mit']]; haken = [e for e in el if e['inner']]
    pruef('Raster: Felder mit Hakenfeld', len(felder) >= 1 and len(haken) == len(felder), '%d/%d' % (len(felder), len(haken)))
    for e in felder[:3]:
        b = klick(pg, e['x'] + e['w'] * 0.4, e['y'] + e['h'] * 0.6)
        pruef('Raster: Klick aufs Bild markiert nur', arten(b) == ['zeile'] and b[0].get('i') == e['a'].get('i'), str(b))
        h = next((q for q in haken if q['a'].get('i') == e['a'].get('i')), None)
        b = klick(pg, h['x'] + h['w'] / 2, h['y'] + h['h'] / 2) if h else []
        pruef('Raster: Klick aufs Hakenfeld = Haken (teil)', arten(b) == ['teil'], str(b))
    pg.close()
    # TB1: Fenster über 400 Zeilen - Raster mit 460 Aufnahmen, gezeigt werden 400-459, markiert 420
    zf = copy.deepcopy(z2); r0 = zf['tv']['rtt']; zf['tv']['rtt'] = [copy.deepcopy(r0[i % len(r0)]) for i in range(60)]
    zf['tv'].update({'rt0': 400, 'rtn': 460, 'rtf': 420}); zf['tv'].pop('rts', None)
    pg = seite(br, zf, l2); el = pg.evaluate(FL); ii = sorted({e['a'].get('i') for e in el if not e['inner'] and e['mit']})
    pruef('Fenster (Raster): nur echte Stellen 400-459, Markierung 420 dabei', bool(ii) and ii[0] >= 400 and ii[-1] < 460 and 420 in ii, str(ii))
    AX = "() => [...document.querySelectorAll('.k[data-a]')].map(e => JSON.parse(e.dataset.a))"
    kn = [a for a in pg.evaluate(AX) if a.get('a') == 'teil']
    pruef('Fenster (Raster): ✕ schickt die echte Stelle 420', any(a.get('i') == 420 for a in kn), str([a.get('i') for a in kn][:20]))
    pg.close()
    zf['tv']['rtf'] = 10   # markierte Zeile liegt nicht im Fenster
    pg = seite(br, zf, l2); ax = pg.evaluate(AX)
    pruef('Markierung außerhalb: kein rohes ✕ und kein Haken auf Zeile 10', not any(a.get('b') == 'taste' and a.get('t') == 'X' for a in ax) and not any(a.get('a') == 'teil' and a.get('i') == 10 for a in ax), str([a for a in ax if a.get('t') == 'X' or a.get('i') == 10]))
    BEF.clear(); pg.keyboard.press('Enter'); pg.wait_for_timeout(300)
    pruef('Markierung außerhalb: Enter schickt nichts', not BEF, str(BEF))
    pg.close()
    zl = copy.deepcopy(z1); n1 = len(zl['tv']['rtt']); zl['tv'].update({'rt0': 400, 'rtn': 400 + n1, 'rtf': 401, 'rtsi': 5, 'rtsn': 9}); zl['tv'].pop('rts', None)
    pg = seite(br, zl, l1); el = pg.evaluate(FL); ii = sorted({e['a'].get('i') for e in el if not e['inner'] and e['mit']})
    tx = pg.evaluate("() => document.body.innerText")
    pruef('Fenster (Zeilenliste): echte Stellen ab 400', bool(ii) and ii[0] >= 400, str(ii))
    pruef('Fenster (Zeilenliste): Seite der ganzen Liste "Seite 6 von 9"', 'Seite 6 von 9' in tx, '')
    pg.close(); br.close()
srv.shutdown()
print('INFO rt_klick: %d Fehler' % FEHLER)
sys.exit(min(FEHLER, 100))
