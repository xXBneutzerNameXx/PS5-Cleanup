# PS5 Cleanup 2.0 (26.12.2026): Wächter der Baustein-Grenzen. Aufruf: python3 -I test/grenzen.py <projektordner>
# Meldet FAIL, wenn eine Kern-Datei eine Funktion aus einem Baustein aufruft, den sie laut test/bausteine.txt nicht benutzen
# darf (außer den dort genannten Ausnahmen), oder wenn eine Datei in kern/ keinem Baustein zugeordnet ist.
import re, os, sys, glob
R = sys.argv[1].rstrip('/') + '/'
zu, darf, aus = [], {}, set()
for z in open(R + 'test/bausteine.txt', encoding='utf-8'):
    z = z.split('#')[0].strip()
    if not z: continue
    if z.startswith('DARF '): b, r = z[5:].split(':'); darf[b.strip()] = set(r.split())
    elif z.startswith('AUSNAHME '): aus |= set(z.split()[1:])
    else: b, r = z.split(':'); zu += [(p, b.strip()) for p in r.split()]
def baustein(rel):
    for p, b in zu:
        if rel == p or (p.endswith('/') and rel.startswith(p)) or (not p.endswith(('.c', '.h', '/')) and rel.startswith(p)): return b
    return None
fehler = 0
dateien = sorted(glob.glob(R + 'kern/*') + glob.glob(R + 'kern/suche/*.c'))
dateien = [d for d in dateien if os.path.isfile(d)]
for d in dateien:
    rel = d[len(R):].replace(chr(92), '/')
    if baustein(rel) is None: print('FAIL Baustein-Grenzen: ' + rel + ' ist keinem Baustein zugeordnet (test/bausteine.txt)'); fehler += 1
defn = re.compile(r'^(?!static)[a-zA-Z_][\w \*]*?\b([a-z_][a-z0-9_]{2,})\s*\([^;]*\)\s*\{?\s*$', re.M)
quellen = [d for d in dateien if d.endswith('.c')] + sorted(glob.glob(R + 'app/*.c') + glob.glob(R + 'app/teile/*.c'))
text, eigen = {}, {}
for d in quellen:
    rel = d[len(R):].replace(chr(92), '/'); s = open(d, encoding='utf-8', errors='replace').read()
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S); s = re.sub(r'//[^\n]*', ' ', s); s = re.sub(r'"(?:[^"\\n]|\.)*"', '""', s)
    text[rel] = s
    for m in defn.finditer(s):
        n = m.group(1)
        if n not in ('if', 'for', 'while', 'switch', 'return', 'sizeof', 'main'): eigen.setdefault(n, rel)
aufrufe = 0
for rel, s in text.items():
    b = baustein(rel)
    if b not in darf: continue
    for n in set(re.findall(r'\b([a-z_][a-z0-9_]{2,})\s*\(', s)):
        if n not in eigen: continue
        b2 = baustein(eigen[n])
        if b2 is None or b2 == b or b2 in darf[b] or n in aus: continue
        print('FAIL Baustein-Grenzen: %s (%s) ruft %s aus %s (%s) - nicht erlaubt' % (rel, b, n, eigen[n], b2)); fehler += 1
    aufrufe += 1
print('Baustein-Grenzen: %d Dateien geprüft, %d Verstöße' % (aufrufe, fehler))
sys.exit(1 if fehler else 0)
