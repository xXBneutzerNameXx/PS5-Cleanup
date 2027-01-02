#!/usr/bin/env python3
# NEU 1.7 (Punkt 10, Prüfungen 635/638: "Es gibt weiter keine automatische Prüfung, die zitierte App-Begriffe mit kern/sprachen_tab.h
# vergleicht, und keine, die die Anleitungen in der ZIP mit doku/release_* vergleicht"):
#   1. jeder in Anführungszeichen zitierte Begriff der vier Anleitungen (LIESMICH, README_EN, LEEME, LEIAME) muss in dieser Sprache als
#      Text der App vorkommen (T/TW/TP und die Browserseite L/LF; Spanisch/Portugiesisch aus sprachen/es.tsv, pt.tsv) - sonst steht in der
#      Anleitung ein Knopf oder eine Meldung, die es so nicht (mehr) gibt. Was bewusst kein Text der App ist (Sonys Menüs, Fehlertexte des
#      Systems), steht mit Grund in test/doku/anleitung_ausnahmen.txt.
#      Seit Prüfung 681 (B-6) ebenso die zehn Startseiten (doku/release_<v>/startseiten) und der Release-Text (doku/RELEASE_<v>_GITHUB_ENTWURF.md).
#   2. liegt die veröffentlichte ZIP (Versionen/<v>/Release/PS5-Cleanup-<v>.zip) da, müssen ihre Anleitungen Byte für Byte die aus
#      doku/release_<v> sein.
# Geprüft wird doku/release_<v> der Version im Bau (VERSION_HAUPT) - gibt es sie noch nicht, nichts. Von Hand: [--version 1.6]
import os, re, sys, zipfile
Q = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(Q, 'sprachen'))
import sprachen as S

ANL = {'de': 'LIESMICH.txt', 'en': 'README_EN.txt', 'es': 'LEEME.txt', 'pt': 'LEIAME.txt', 'fr': 'LISEZMOI.txt', 'it': 'LEGGIMI.txt'}   # 1.7: fr/it
ANL.update({'ar': 'README_AR.txt', 'ru': 'README_RU.txt', 'pl': 'README_PL.txt', 'tr': 'README_TR.txt'})   # 1.9: ar/ru/pl/tr
START = {'en': 'README.md', 'de': 'README.de.md', 'es': 'README.es.md', 'pt': 'README.pt.md', 'fr': 'README.fr.md', 'it': 'README.it.md',
         'ar': 'README.ar.md', 'ru': 'README.ru.md', 'pl': 'README.pl.md', 'tr': 'README.tr.md'}   # Prüfung 681 (B-6)
ENTWURF_SPR = ['en', 'de', 'es', 'pt', 'fr', 'it', 'ar', 'ru', 'pl', 'tr']   # Reihenfolge der Abschnitte im Release-Text
def md_ohne_code(s):
    """Markdown: Code, Links-Ziele und HTML-Attribute sind keine Zitate"""
    s = re.sub(r'`[^`\n]*`', '', s); s = re.sub(r'\]\([^)\s]*\)', ']', s)
    return re.sub(r'<[^>\n]*>', '', s)
fehler = 0
def ok(t): print('OK   ' + t)
def fail(t):
    global fehler; fehler += 1; print('FAIL ' + t)

def text(roh):
    return S.roh_zu_bytes(roh).decode('utf-8', 'replace')
PLATZ = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:ll|l|z|hh|h)?[diuxXsf]|\{\d\}')
def norm(t, ui=False):
    """vergleichbar machen: klein, ein Leerzeichen, Gedankenstriche wie -, Zahlen und Platzhalter (%d, %s, {0}) als #"""
    t = t.replace('...', '\u2026').replace('\u00a0', ' ').replace('\u2019', "'").replace('\u2013', '-').replace('\u2014', '-')
    if ui: t = PLATZ.sub('#', t)
    t = t.replace('\u200e', '').replace('\u200f', '')   # Prüfung 681: Richtungszeichen (Arabisch) sind kein Unterschied
    t = re.sub(r'\d+(?:[.,]\d+)*', '#', t)   # Prüfung 681: "Update 1.9 verfügbar" = "Update %s verfügbar"
    return re.sub(r'\s+', ' ', t).strip().lower()

def ui_texte():
    tx = {s: set() for s in ('de', 'en', 'es', 'pt', 'fr', 'it', 'ar', 'ru', 'pl', 'tr')}
    for d in S.QUELLEN:
        for root, dirs, files in os.walk(os.path.join(Q, d)):
            dirs[:] = [x for x in dirs if x not in S.AUSLASSEN]
            for f in files:
                p = os.path.join(root, f)
                if f.endswith(('.c', '.h')): namen = {'T', 'TW', 'TP', 'SWT'}
                elif f.endswith('.html'): namen = {'L', 'LF'}
                else: continue
                q = open(p, encoding='utf-8', errors='replace').read()
                for de, en in S.paare(S.zerlege(q), namen):
                    tx['de'].add(norm(text(de), True)); tx['en'].add(norm(text(en), True))
                for en, de in re.findall(r'SP_EN \? "((?:[^"\\]|\\.)*)" : "((?:[^"\\]|\\.)*)"', q):   # Zeilen mit SP_EN ? "en" : "de"
                    tx['de'].add(norm(text(de), True)); tx['en'].add(norm(text(en), True))
    for spr in ('es', 'pt', 'fr', 'it', 'ar', 'ru', 'pl', 'tr'):
        d, _ = S.lies(spr)
        for v in d.values():
            if v: tx[spr].add(norm(text(v), True))
    return tx

def ausnahmen():
    a = set(); p = os.path.join(Q, 'test', 'doku', 'anleitung_ausnahmen.txt')
    if os.path.exists(p):
        for z in open(p, encoding='utf-8').read().split('\n'):
            if not z.strip() or z.startswith('#'): continue
            t = z.split('\t')
            if len(t) >= 3 and t[2].strip(): a.add((t[0], norm(t[1])))
            else: fail(f'Ausnahme ohne Grund: {z}')
    return a

def zitate(s):
    z = re.findall(r'"([^"\r\n]{2,45})"', s) + re.findall(r'„([^“\r\n]{2,45})“', s) + re.findall(r'“([^”\r\n]{2,45})”', s) + re.findall(r'«([^»\r\n]{2,45})»', s)
    # Dateinamen sind keine Texte der App; was mit Leerzeichen oder Satzzeichen beginnt oder endet, ist der Text ZWISCHEN zwei Zitaten
    z = [x for x in z if not re.match(r'^[\w./:-]+\.(elf|txt|zip|json|pkg|bin)$', x, re.I) and not re.match(r'^[\s.,;:(]|[\s,;:(]$', x)]
    return [re.sub(r'\s*(…|\.\.\.)$', '', x) for x in z]   # "Neue Version ..." = Anfang eines Textes

def main():
    v = None
    if '--version' in sys.argv: v = sys.argv[sys.argv.index('--version') + 1]
    if not v:   # die Version, die gerade gebaut wird (VERSION_HAUPT in app/app.c)
        m = re.search(r'#define VERSION_HAUPT "([0-9.]+)"', open(os.path.join(Q, 'app', 'app.c'), encoding='utf-8', errors='replace').read())
        v = m.group(1) if m else '?'
    rd = os.path.join(Q, 'doku', 'release_' + v)
    if not os.path.isdir(rd):   # vor dem Release gibt es die Anleitungen dieser Version noch nicht
        print(f'INFO noch keine Anleitungen doku/release_{v} - nichts zu prüfen (von Hand: --version 1.6)'); print('FEHLERZAHL 0'); return 0
    print(f'== Anleitungen doku/release_{v}')
    tx = ui_texte(); aus = ausnahmen()
    print('INFO Texte der App: ' + ', '.join(f'{s} {len(t)}' for s, t in tx.items()))
    def pruefe(name, spr, s):
        fehlt = []
        for q in sorted(set(zitate(s))):
            n = norm(q)
            if (spr, n) in aus: continue
            if any(n in t for t in tx[spr]): continue
            fehlt.append(q)
        if fehlt:
            for q in fehlt: fail(f'{name}: zitierter Begriff "{q}" ist kein Text der App ({spr})')
        else: ok(f'{name}: alle zitierten Begriffe sind Texte der App ({spr})')
    for spr, f in ANL.items():
        p = os.path.join(rd, f)
        if not os.path.exists(p): fail(f'{f} fehlt'); continue
        pruefe(f, spr, open(p, encoding='utf-8-sig').read())
    # Prüfung 681 (B-6): auch die Startseiten und der Release-Text zitieren die App - gleiche Prüfung
    sd = os.path.join(rd, 'startseiten')
    if os.path.isdir(sd):
        for spr, f in START.items():
            p = os.path.join(sd, f)
            if not os.path.exists(p): fail(f'startseiten/{f} fehlt'); continue
            pruefe('startseiten/' + f, spr, md_ohne_code(open(p, encoding='utf-8-sig').read()))
    # Prüfung 794 P3-3: auch die einzelnen Änderungslisten (docs/CHANGELOG_<v>_<l>.md) zitieren die App
    cd = os.path.join(rd, 'changelog')
    if os.path.isdir(cd):
        for spr in ANL:
            if spr in ('de', 'en'): continue   # stehen ganz im Release-Text
            f = f'CHANGELOG_{v}_{spr}.md'; p = os.path.join(cd, f)
            if not os.path.exists(p): fail(f'changelog/{f} fehlt'); continue
            pruefe('changelog/' + f, spr, md_ohne_code(open(p, encoding='utf-8-sig').read()))
    # Prüfung 794 P3-2: der Lizenzzusatz (ab 2.0) liegt zweimal da und muss gleich sein
    zusatz = []
    lz = os.path.join(Q, 'doku', 'LIZENZ_ZUSATZ.txt')
    if os.path.exists(lz):
        zusatz = ['LIZENZ_ZUSATZ.txt']; l2 = os.path.join(rd, 'LIZENZ_ZUSATZ.txt')
        if os.path.exists(l2) and open(lz, 'rb').read() == open(l2, 'rb').read(): ok('LIZENZ_ZUSATZ.txt: beide Exemplare gleich')
        else: fail(f'LIZENZ_ZUSATZ.txt fehlt in doku/release_{v} oder weicht ab')
    ep = os.path.join(Q, 'doku', f'RELEASE_{v}_GITHUB_ENTWURF.md')
    if os.path.exists(ep):
        teile = re.split(r'\n<details>\n', open(ep, encoding='utf-8-sig').read())
        if len(teile) != len(ENTWURF_SPR): fail(f'{os.path.basename(ep)}: {len(teile)} Sprach-Abschnitte statt {len(ENTWURF_SPR)}')
        else:
            for spr, t in zip(ENTWURF_SPR, teile): pruefe(f'{os.path.basename(ep)} ({spr})', spr, md_ohne_code(t))
    z = os.path.join(os.environ.get('ANLEITUNG_QUELLE', Q), '..', 'Versionen', v, 'Release', f'PS5-Cleanup-{v}.zip')   # im Gesamttest: der Projektordner
    if not os.path.exists(z): print(f'INFO keine veröffentlichte ZIP {os.path.relpath(z, Q)} - Vergleich übersprungen')
    else:
        with zipfile.ZipFile(z) as zf:
            namen = zf.namelist()
            for f in list(ANL.values()) + ['HINWEISE_LIZENZEN.txt'] + zusatz:
                m = [n for n in namen if n.rsplit('/', 1)[-1] == f]
                if len(m) != 1: fail(f'ZIP: {f} {"fehlt" if not m else "mehrfach"}'); continue
                if zf.read(m[0]) == open(os.path.join(rd, f), 'rb').read(): ok(f'ZIP: {f} gleich wie doku/release_{v}')
                else: fail(f'ZIP: {f} weicht von doku/release_{v} ab')
    print(f'FEHLERZAHL {fehler}')
    return 1 if fehler else 0

if __name__ == '__main__':
    sys.exit(main())
