#!/usr/bin/env python3
# NEU 1.9: setzt arabische Übersetzungen in sprachen/ar.tsv ein. Eingabe: Zeilen "Zeilennummer<TAB>Arabisch" (Nummer = Zeile in ar.tsv).
# Prüft je Zeile: gleiche Platzhalter (%d, %s, {0} …), gleiche Leerzeichen am Anfang/Ende, gleich viele \n und \" wie im Englischen.
# Bei einem Fehler wird nichts geschrieben.
import sys, re
sys.stdout.reconfigure(encoding="utf-8")
tsv = sys.argv[1]
PLATZ = re.compile(r'%(?:%|[-+ #0]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:ll|l|z|h|hh|j|t)?[diouxXcsSfFeEgGp])|\{\d\}')
z = open(tsv, encoding='utf-8').read().split('\n')
fehler = 0; neu = {}
for datei in sys.argv[2:]:
    for zeile in open(datei, encoding='utf-8').read().split('\n'):
        if not zeile.strip(): continue
        t = zeile.split('\t', 1)
        if len(t) != 2 or not t[0].strip().isdigit(): print('FORMAT:', zeile[:80]); fehler += 1; continue
        i = int(t[0]) - 1; ar = t[1]
        if i < 0 or i >= len(z) or '\t' not in z[i]: print('ZEILE FEHLT:', t[0]); fehler += 1; continue
        en = z[i].split('\t')[0]
        # Leerzeichen am Rand wie im Englischen (Editoren schneiden sie am Zeilenende gern ab)
        ar = en[:len(en) - len(en.lstrip(' '))] + ar.strip(' ') + en[len(en.rstrip(' ')):]
        if sorted(PLATZ.findall(ar)) != sorted(PLATZ.findall(en)): print(f'PLATZHALTER {i+1}: {en!r} / {ar!r}'); fehler += 1
        if (en[:1] == ' ') != (ar[:1] == ' ') or (en[-1:] == ' ') != (ar[-1:] == ' '): print(f'LEERZEICHEN {i+1}: {en!r} / {ar!r}'); fehler += 1
        if en.count('\\n') != ar.count('\\n'): print(f'ZEILENUMBRUCH {i+1}: {en.count(chr(92)+"n")} / {ar.count(chr(92)+"n")}'); fehler += 1
        if en.count('\\"') != ar.count('\\"'): print(f'ANFUEHRUNG {i+1}'); fehler += 1
        if '\t' in ar: print(f'TAB {i+1}'); fehler += 1
        neu[i] = en + '\t' + ar
if fehler: print(fehler, 'Fehler - nichts geschrieben'); sys.exit(1)
for i, v in neu.items(): z[i] = v
open(tsv, 'w', encoding='utf-8', newline='\n').write('\n'.join(z))
leer = sum(1 for l in z if '\t' in l and not l.split('\t', 1)[1].strip())
print(len(neu), 'eingesetzt, noch leer:', leer)
