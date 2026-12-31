# PS5 Cleanup 2.0 (26.12.2026): Welche Bausteine hat eine Änderung berührt - und welche festen Konsolen-Testpunkte
# braucht sie? Aufruf (im Projektordner): python3 -I test/aenderung.py [git-Stand, Vorgabe HEAD]
# Der PC-Gesamttest läuft immer. Siehe doku/UMBAU_BAUSTEINE.md, Abschnitt 3.
import os, sys, subprocess
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
zu = []
for z in open(os.path.join(R, 'test', 'bausteine.txt'), encoding='utf-8'):
    z = z.split('#')[0].strip()
    if z and not z.startswith(('DARF ', 'AUSNAHME ')): b, r = z.split(':'); zu += [(p, b.strip()) for p in r.split()]
def baustein(rel):
    for p, b in zu:
        if rel == p or (p.endswith('/') and rel.startswith(p)) or (not p.endswith(('.c', '.h', '/')) and rel.startswith(p)): return b
    if rel.startswith(('test/', 'doku/', 'pruefung/', 'werkzeug/')): return '-'
    return '?'
ref = sys.argv[1] if len(sys.argv) > 1 else 'HEAD'
g = lambda *a: subprocess.run(['git', '-C', R] + list(a), capture_output=True, text=True, encoding='utf-8').stdout.split('\n')
top = g('rev-parse', '--show-toplevel')[0]; pre = os.path.relpath(R, top).replace(chr(92), '/') + '/'
geaendert = set(x for x in g('diff', '--name-only', ref, '--', '.') + g('ls-files', '--others', '--exclude-standard', '--full-name', '.') if x)
NAME = {'G': 'Grundlage', 'S': 'Schutz', 'E': 'Erkennung', 'L': 'Löschen', 'B': 'Sicherung', 'O': 'Oberfläche', 'P': 'Start/Installation', '-': 'nur Tests/Doku', '?': 'nicht zugeordnet'}
PUNKT = {'P': 'K-P Start (ELF laden: 14.xx App öffnet sich, .23 Vollbild)', 'O': 'K-O Oberfläche (Hauptseiten als Bild ansehen)',
         'E': 'K-E Erkennung (Nachschauen, Liste mit gespeicherter Liste vergleichen)', 'S': 'K-S Schutz (PC-Tests genügen, an der Konsole mit K-L)',
         'L': 'K-L Löschen (fester Testeintrag auf der .102, Dateiliste vorher/nachher)', 'B': 'K-B Sicherung (sichern, löschen, zurückholen, Abbruch - nur .102)'}
je = {}
for f in sorted(geaendert):
    if not f.startswith(pre): continue
    rel = f[len(pre):]; je.setdefault(baustein(rel), []).append(rel)
if not je: print('Keine Änderung gegenüber ' + ref + '.'); sys.exit(0)
for b in sorted(je): print('%s (%d): %s' % (NAME[b], len(je[b]), ', '.join(je[b][:8]) + (' ...' if len(je[b]) > 8 else '')))
alle = 'G' in je or '?' in je
punkte = list(PUNKT) if alle else [b for b in PUNKT if b in je]
print('\nPC-Gesamttest: immer (test/kern/lauf_alle_schnell.sh).')
if alle: print('Grundlage oder nicht zugeordnete Datei geändert: alle Konsolen-Testpunkte.')
print('Konsolen-Testpunkte: ' + ('keine' if not punkte else ''))
for b in punkte: print('  ' + PUNKT[b])
print('Sichern/Bereinigen nötig: ' + ('ja, nur auf der .102' if any(b in punkte for b in 'LB') else 'nein'))
