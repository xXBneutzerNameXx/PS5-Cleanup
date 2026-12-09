# Schritt 6: Endzustand mit Selbstschutz gegen Endzustand ohne Selbstschutz (= Verhalten 1.0.5) prüfen.
#   python3 pruefe_schutz.py <variante> <baum_ohne_schutz> <baum_mit_schutz> <schutzliste>
# Regeln:
#  1. Was ohne Schutz stehen bleibt, bleibt auch mit Schutz stehen (der Schutz löscht nie mehr).
#  2. Was NUR mit Schutz stehen bleibt, muss geschützt sein (selbst, darin oder Elternordner davon),
#     bei "unsicher" auch alles unter user/data und jeder Ordner "homebrew".
#  3. Die erwarteten Teile von Launcher und PS5 Cleanup sind da; fremde Homebrew-App ist weg (außer unsicher).
import sys, re
var, f_off, f_on, f_schutz = sys.argv[1:5]
def baum(f):
    s = set()
    for z in open(f, encoding='utf-8', errors='surrogateescape'):
        t = z.rstrip('\n').split(' ', 2)
        if len(t) == 3 and t[2]: s.add(t[2])
    return s
off, on = baum(f_off), baum(f_on)
schutz = [z[7:].strip().lstrip('/') for z in open(f_schutz, encoding='utf-8') if z.startswith('SCHUTZ /')]
unsicher = any('unsicher=True' in z for z in open(f_schutz, encoding='utf-8'))
fehler = 0
def f(t):
    global fehler; fehler += 1; print('FAIL', t)
mehr_geloescht = off - on
if mehr_geloescht: f('mit Schutz mehr gelöscht als ohne: %s' % sorted(mehr_geloescht)[:5])
else: print('OK   der Schutz löscht nie mehr als 1.0.5')
# unsicher: ShadowMount-Spiele, deren Spieldatei in den gesperrten Homebrew-Daten liegt, werden samt
# Kachel nicht angeboten (sonst würde nur die halbe Sache gelöscht) - ihre Kachel bleibt also stehen.
sm_ids = set(re.match(r'user/app/([^/]+)/', p).group(1) for p in on if re.match(r'user/app/[^/]+/mount(_img)?\.lnk$', p))
def geschuetzt(p):
    if unsicher:
        m = re.match(r'(user/app|user/appmeta|system_data/priv/appmeta)/([^/]+)', p)
        if m and m.group(2) in sm_ids: return True
    for q in schutz:
        if p.lower() == q.lower() or p.lower().startswith(q.lower() + '/') or q.lower().startswith(p.lower() + '/'): return True
    # 1.0.6 (da_Chris86 28.10.2026): der Homebrew Launcher ist nicht mehr geschützt
    if unsicher and (p == 'user/data' or p.startswith('user/data/') or re.search(r'(?i)(^|/)homebrew(/|$)', p)): return True
    return False
nur_mit = sorted(on - off)
falsch = [p for p in nur_mit if not geschuetzt(p)]
if falsch: f('mit Schutz stehen geblieben, aber nicht geschützt: %s' % falsch[:8])
else: print('OK   nur geschützte Teile bleiben zusätzlich stehen (%d)' % len(nur_mit))
# NEU 1.4 (#312, da_Chris86 28.11.2026): geschützt sind nur noch die festen eigenen Orte - Kopien von PS5 Cleanup (homebrew/PS5Cleanup,
# MeinCleaner) werden nicht mehr gesucht und gehen mit; "unsicher" sperrt nichts mehr (v4 wie die anderen)
erwartet = ['user/data/PS5Cleanup/einstellungen.txt']
fehlt = [p for p in erwartet if p not in on]
if fehlt: f('geschützte Teile fehlen nach der Bereinigung: %s' % fehlt)
else: print('OK   die eigenen Daten (user/data/PS5Cleanup) sind nach der vollständigen Bereinigung noch da')
kopien = [p for p in on if re.match(r'(user/data|mnt/ext1)/homebrew/(PS5Cleanup|MeinCleaner)/', p)]
if kopien: f('Kopien von PS5 Cleanup stehen noch (seit #312 gehen sie mit): %s' % kopien[:5])
else: print('OK   seit #312: die Kopien von PS5 Cleanup sind mit gelöscht')
if any(p.startswith('user/data/homebrew/AndereApp') for p in on): f('fremde Homebrew-App wurde nicht gelöscht')
else: print('OK   fremde Homebrew-App (AndereApp) wurde wie bisher gelöscht')
if unsicher: f('unsicher=True - seit #312 gibt es das nicht mehr')
print('FEHLERZAHL %d' % fehler)
