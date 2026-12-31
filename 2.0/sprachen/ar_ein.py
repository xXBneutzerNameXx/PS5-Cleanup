#!/usr/bin/env python3
# Setzt arabische Übersetzungen in sprachen/ar.tsv ein (englischer Text -> Arabisch). Prüft: Text existiert, gleiche Platzhalter,
# Leerzeichen am Anfang/Ende wie im Englischen. Bei Fehlern wird nichts geschrieben.
import sys, re, json
tsv, js = sys.argv[1], sys.argv[2]
PLATZ = re.compile(r'%(?:%|[-+ #0]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:ll|l|z|h|hh|j|t)?[diouxXcsSfFeEgGp])|\{\d\}')
ue = json.load(open(js, encoding='utf-8'))
z = open(tsv, encoding='utf-8').read().split('\n')
idx = {l.split('\t')[0]: i for i, l in enumerate(z) if '\t' in l}
fehler = 0
for en, ar in ue.items():
    if en not in idx: print('FEHLT:', repr(en)); fehler += 1; continue
    if sorted(PLATZ.findall(ar)) != sorted(PLATZ.findall(en)): print('PLATZHALTER:', repr(en), repr(ar)); fehler += 1
    if (en[:1] == ' ') != (ar[:1] == ' ') or (en[-1:] == ' ') != (ar[-1:] == ' '): print('LEERZEICHEN:', repr(en)); fehler += 1
if fehler: print(fehler, 'Fehler - nichts geschrieben'); sys.exit(1)
for en, ar in ue.items(): z[idx[en]] = en + '\t' + ar
open(tsv, 'w', encoding='utf-8', newline='\n').write('\n'.join(z))
print(len(ue), 'eingesetzt')
