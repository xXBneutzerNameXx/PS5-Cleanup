#!/usr/bin/env python3
# Hilfe zum Übersetzen: liest eine Datei mit Zeilen "Nummer<TAB>Spanisch<TAB>Portugiesisch" (Nummer = Zeile in es.tsv/pt.tsv)
# und setzt die Übersetzungen ein. Prüft: Leerzeichen am Anfang/Ende wie im Englischen, gleiche Platzhalter.
import sys, os, re
Q = os.path.dirname(os.path.abspath(__file__))
PLATZ = re.compile(r'%(?:%|[-+ #0]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:ll|l|z|h|hh|j|t)?[diouxXcsSfFeEgGp])')
def lies(s): return open(os.path.join(Q, s + '.tsv'), encoding='utf-8').read().split('\n')
es, pt = lies('es'), lies('pt'); fehler = 0; n = 0
for z in open(sys.argv[1], encoding='utf-8').read().split('\n'):
    if not z.strip(): continue
    t = z.split('\t')
    if len(t) != 3: print('FORMAT:', z[:80]); fehler += 1; continue
    i = int(t[0]) - 1; en = es[i].split('\t')[0]
    assert pt[i].split('\t')[0] == en
    for ue in t[1:]:
        if PLATZ.findall(ue) != PLATZ.findall(en): print(f'PLATZHALTER {i+1}: {en!r} / {ue!r}'); fehler += 1
        if (en[:1] == ' ') != (ue[:1] == ' ') or (en[-1:] == ' ') != (ue[-1:] == ' '): print(f'LEERZEICHEN {i+1}: {en!r} / {ue!r}'); fehler += 1
    es[i] = en + '\t' + t[1]; pt[i] = en + '\t' + t[2]; n += 1
if fehler: print(fehler, 'Fehler - nichts geschrieben'); sys.exit(1)
open(os.path.join(Q, 'es.tsv'), 'w', encoding='utf-8', newline='\n').write('\n'.join(es))
open(os.path.join(Q, 'pt.tsv'), 'w', encoding='utf-8', newline='\n').write('\n'.join(pt))
print(n, 'eingesetzt')
