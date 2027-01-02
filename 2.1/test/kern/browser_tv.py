# NEU 1.8 (Teil von lauf_browser_tv.sh): app/fern_seite.html mit den Daten jeder Szene im Browser zeigen und die sichtbaren Wörter mit
# denen vergleichen, die der Fernseher gezeichnet hat. Aufruf: browser_tv.py <testordner> <app-ordner> <erlaubt.txt> <ergebnisordner>
import sys, os, re, glob, json, threading, http.server, shutil
from playwright.sync_api import sync_playwright
T, APP, ERL, ERG = sys.argv[1:5]
os.makedirs(ERG, exist_ok=True)
for f in glob.glob(ERG + '/*'): os.remove(f)
D = {'dv0.ttf': '../probelauf/fremd/DejaVuSans.ttf', 'dv1.ttf': '../probelauf/fremd/DejaVuSans-Bold.ttf', 'inter0.otf': 'bilder_11/Inter-Medium.ttf', 'inter1.otf': 'bilder_11/Inter-Bold.otf', 'inter2.otf': 'bilder_11/Inter-SemiBold.otf',
     'inter3.otf': 'bilder_11/Inter-ExtraBold.otf', 'hg.png': 'bilder_11/hintergrund.png', 'banner.jpg': 'bilder_11/banner.jpg',
     'logo.png': 'bilder_11/logo_schrift_36.png', 'sprachen.json': '../sprachen/sprachen_web.json'}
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
        if p == '/liste' and AKT.get('l'): return self.senden(200, 'application/json', AKT['l'])
        self.senden(404, 'text/plain', b'')
class S(http.server.ThreadingHTTPServer):
    def handle_error(self, request, client_address): pass   # Seite geschlossen, während /zustand wartete

SICHTBAR = """() => {
  const B = document.querySelector('#buehne'), aus = [];
  const clip = el => { const r = []; for (let e = el.parentElement; e && e !== document.body; e = e.parentElement) {
      const s = getComputedStyle(e); if (s.display === 'none' || s.visibility === 'hidden' || +s.opacity === 0) return null;
      if (/(hidden|auto|scroll|clip)/.test(s.overflow + s.overflowX + s.overflowY)) r.push(e.getBoundingClientRect()); } return r; };
  const w = document.createTreeWalker(B, NodeFilter.SHOW_TEXT); let n;
  while ((n = w.nextNode())) {
    const t = n.textContent; if (!t.trim()) continue;
    const c = clip(n); if (!c) continue;
    const re = /\\S+/g; let m;
    while ((m = re.exec(t))) {
      const r = document.createRange(); r.setStart(n, m.index); r.setEnd(n, m.index + m[0].length);
      const q = r.getBoundingClientRect(); if (!q.width || !q.height) continue;
      const mx = q.left + q.width / 2, my = q.top + q.height / 2;
      if (mx < 0 || my < 0 || mx > innerWidth || my > innerHeight) continue;
      if (c.every(k => mx >= k.left && mx <= k.right && my >= k.top && my <= k.bottom)) aus.push(m[0]);
    }
  }
  return aus.join(' ');
}"""
# 1.8 (Vergleich auf Spanisch: Rückfrage länger als der Kasten - der Fernseher blätterte mit ↓ weiter, der Browser blieb oben stehen):
# der ganze Text der Blätter-Bereiche des Browsers (.sc) - ein Wort, das der Fernseher zeigt und der Browser nur weiter unten im
# Bereich hat, ist da. Umgekehrt zählt der ganze Text der Rückfrage (z.json frage.text) wie die ~-Zeilen des Fernsehers.
BLAETTERN = """() => Array.from(document.querySelectorAll('#buehne .sc')).map(e => e.innerText).join(' ')"""
RAND = '.,:;!?()[]{}„“”"\'‚‘’«»–—-·•✓✔✕×○△□↑↓←→⚠/|+%'
def woerter(text):
    w = set()
    for t in re.split(r'\s+', text):
        if '…' in t or '...' in t: continue          # gekürzt - Ende hängt von der Breite ab
        if t in ('-', '\u2013', '\u2014'): w.add(t); continue   # 1.8: Gedankenstrich allein zählt mit - sonst fiel "-" statt "–" nicht auf
        t = t.strip(RAND)
        if t: w.add(t)
    return w
erlaubt = []
if os.path.exists(ERL):
    for z in open(ERL, encoding='utf-8'):
        z = z.rstrip('\n')
        if not z.strip() or z.startswith('#'): continue
        s = z.split('\t')
        if len(s) >= 4: erlaubt.append((s[0], s[1], s[2]))
def ok(szene, seite, wort):
    return any((e[0] == '*' or re.fullmatch(e[0], szene)) and e[1] == seite and (e[2] == wort or (e[2].startswith('re:') and re.fullmatch(e[2][3:], wort))) for e in erlaubt)
def pruefen(liste):   # ein Teil der Szenen: eigener kleiner Server (AKT gilt je Prozess) und eigener Browser
    srv = S(('127.0.0.1', 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
    URL = 'http://127.0.0.1:%d/' % srv.server_address[1]
    aus = {}
    with sync_playwright() as pw:
        b = pw.chromium.launch()
        for zj in liste:
            n = zj[:-7]; szene = os.path.basename(os.path.dirname(zj)) + '/' + os.path.basename(n)
            tv_t = n + '_texte.txt'
            if not os.path.exists(tv_t) or os.path.getsize(zj) == 0: aus[zj] = (1, 'FAIL %s: Texte oder Daten fehlen' % szene); continue
            AKT['z'] = open(zj, 'rb').read(); lj = n + '_l.json'; AKT['l'] = open(lj, 'rb').read() if os.path.exists(lj) and os.path.getsize(lj) else None
            pg = b.new_page(viewport={'width': 1920, 'height': 1080}); pg.goto(URL); pg.wait_for_timeout(1800)
            # NEU 1.8 (11.12.2026): die Seite zeigt Zahlen weich an (app/fern_seite.html weich(): "50 %" läuft hoch, je Bild ein Schritt) -
            # unter Last zeichnet der Browser seltener und war nach 1,8 s erst bei "41 %". Erst lesen, wenn die Seite selbst sagt, dass
            # nichts mehr nachläuft (weichMehr == false), dann noch zwei Bilder abwarten.
            try: pg.wait_for_function("() => typeof weichMehr !== 'undefined' && !weichMehr", polling='raf', timeout=20000)
            except Exception: pass   # bleibt es hängen, zeigt der Vergleich den Unterschied
            pg.evaluate("() => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)))")
            bt = pg.evaluate(SICHTBAR); bs = woerter(pg.evaluate(BLAETTERN))
            lu = pg.evaluate("() => typeof STL_LUFT === \"number\" ? [STL_LUFT, STL_STUFE, RT_STUFE ? RT_STUFE.st : null] : null")   # NEU 2.0 (Prüfung 751 Nr. 3/5): Luft und Stufe der Statusleiste, Stufe der Reiter
            open(n + "_browser.txt", "w", encoding="utf-8").write(bt)   # 1.8: was der Browser zeigt - zum Nachsehen bei Abweichungen
            name = szene.replace('/', '__')
            pg.screenshot(path=os.path.join(ERG, name + '_browser.png')); pg.close()
            anz = n.replace('/ref_', '/anz_') + '.bmp'
            if os.path.exists(anz): shutil.copy(anz, os.path.join(ERG, name + '_fernseher.bmp'))
            zl = open(tv_t, encoding='utf-8', errors='replace').read().split('\n')
            # NEU 2.0 (Prüfung 751 Nr. 5): Messzeilen des Fernsehers (seiten_11.h statusleiste11_d "#STL", rueckwahl.h "#RT") - keine Wörter
            mess = {z.split(' ')[0]: dict(p.split('=') for p in z.split(' ')[1:]) for z in zl if z.startswith('#STL ') or z.startswith('#RT ')}
            zl = [z for z in zl if not (z.startswith('#STL ') or z.startswith('#RT '))]
            stufen = []
            if lu and '#STL' in mess and int(mess['#STL']['stufe']) != lu[1]: stufen.append('Stufe der Statusleiste: Fernseher %s, Browser %s' % (mess['#STL']['stufe'], lu[1]))
            if lu and '#RT' in mess and int(mess['#RT']['stufe']) != lu[2]: stufen.append('Stufe der Reiter: Fernseher %s, Browser %s' % (mess['#RT']['stufe'], lu[2]))
            tw = woerter('\n'.join(z for z in zl if not z.startswith('~'))); voll = woerter('\n'.join(z[1:] for z in zl if z.startswith('~'))); bw = woerter(bt)
            try: fv = woerter(((json.loads(AKT['z']).get('frage') or {}).get('text') or '').replace('!!!', ' '))
            except Exception: fv = set()
            nur_tv = sorted(w for w in tw - bw - bs if not ok(szene, 'tv', w)); nur_br = sorted(w for w in bw - tw - voll - fv if not ok(szene, 'browser', w))
            if nur_tv or nur_br: aus[zj] = (1, 'FAIL %s: nur am Fernseher: %s | nur im Browser: %s' % (szene, ' '.join(nur_tv) or '-', ' '.join(nur_br) or '-'))
            else: aus[zj] = (0, 'OK   %s: gleiche Wörter (%d)' % (szene, len(tw)) + (' · Statusleiste Luft %d, Stufe %s, Reiter-Stufe %s (Fernseher: %s)' % (lu[0], lu[1], lu[2], ' '.join(k + ' ' + str(v) for k, v in mess.items())) if lu and szene.startswith('eng_') else ''))
            if stufen: aus[zj] = (1, aus[zj][1] + '\nFAIL %s: %s' % (szene, '; '.join(stufen)))
            if lu and lu[0] < 0: aus[zj] = (1, aus[zj][1] + '\nFAIL %s: Statusleiste im Browser über R1/Reitern (Luft %d statt >= 0, Stufe %s)' % (szene, lu[0], lu[1]))
        b.close()
    srv.shutdown()
    return aus
# 1.8 (Grundvorgabe Rechenleistung, 09.12.2026): die Seiten in mehreren Prozessen gleichzeitig (je ~2 s Wartezeit pro Seite) - Ausgabe in
# fester Reihenfolge. NEU 1.8 (11.12.2026): Zahl der Prozesse nach der Zahl der Threads (die Seiten warten meist nur) statt fest 4.
import multiprocessing
liste = sorted(glob.glob(T + '/*/ref_*_z.json'))
NP = int(os.environ.get('BTV_PROZESSE') or max(4, min(12, (os.cpu_count() or 8) // 3)))
with multiprocessing.get_context('fork').Pool(NP) as pool:
    teile = pool.map(pruefen, [liste[i::NP] for i in range(NP)])
print('INFO %d Seiten in %d Prozessen verglichen' % (len(liste), NP))
alle = {k: v for t in teile for k, v in t.items()}
fehler = 0
for zj in liste:
    f, z = alle.get(zj, (1, 'FAIL %s: nicht geprüft' % zj)); fehler += f; print(z)
sys.exit(min(fehler, 100))
