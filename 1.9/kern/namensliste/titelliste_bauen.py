#!/usr/bin/env python3
"""PS5 Cleanup 1.8 - baut kern/titel_liste.h (eingebaute Namensliste für Reste ohne Namen auf der Konsole).

Quellen:
  1. offizielle Nummern: andshrew/PlayStation-Titles (MIT-Lizenz), Datei All_Titles.tsv (CUSA, PPSA ...)
  2. Homebrew: ProsperoStore-Katalog (prosperostore.net/api/v1/, GPL-3.0-or-later) - Nummer als eigene Angabe, hat Vorrang
  3. Homebrew: JobeesLair-Katalog (JVK3R/JobeesLair-Homebrew index.json, GPL-3.0-or-later) - Nummer nur aus dem Namen der
     Installationsdatei abgelesen; darum nur, wo der ProsperoStore die Nummer nicht kennt, nur eindeutig, nie auf offiziellen Nummern
  4. Homebrew: kern/namensliste/titel_homebrew.tsv (aus den Rückmeldungen; "A | B" = zwei Programme mit derselben Nummer)
Aufruf: python3 titelliste_bauen.py <All_Titles.tsv> <prosperostore.json> <jobees_index.json> <titel_homebrew.tsv> <kern/titel_liste.h>
Regeln (da_Chris86 09.12.2026): offizielle Nummer -> offizieller Name; Homebrew auf offizieller Nummer -> beide Namen; zwei Programme
mit derselben Nummer -> beide; Playden (FAKE78xxx) nie (Nummer je Konsole). Keine Daten aus Piraterie-Stores (Orbit Store, Overdrive):
deren Kataloge werden nicht gelesen."""
import csv, json, re, sys, unicodedata, collections

quelle, prospero, jobees, homebrew, ziel = sys.argv[1:6]
ID = re.compile(r'[A-Z]{4}\d{5}')

def norm(s): return re.sub(r'[^a-z0-9\x80-\uffff]', '', s.lower())
def gleich(a, b):
    x, y = norm(a), norm(b)
    return bool(x and y) and (x == y or x in y or y in x)
def sauber(s):
    s = ' '.join(re.sub(r'[\x00-\x1f\x7f]', ' ', s or '').split())
    return s[:95].rstrip()
def dazu(liste, name, max_n=2):
    name = sauber(name)
    if name and len(liste) < max_n and not any(gleich(name, x) for x in liste): liste.append(name)

offiziell = {}
for r in csv.DictReader(open(quelle, encoding='utf-8'), delimiter='\t'):
    tid = r['titleId'][:9]
    if not ID.fullmatch(tid) or tid.startswith('FAKE78'): continue
    name = sauber(r['name'])
    if name: offiziell.setdefault(tid, name)

hb = collections.defaultdict(list)          # Kennung -> Homebrew-Namen in Reihenfolge des Vorrangs
herkunft = collections.Counter()
d = json.load(open(prospero, encoding='utf-8'))
for x in d.get('apps', []) + d.get('shared', []):
    tid = x.get('titleid') or ''
    if ID.fullmatch(tid) and not tid.startswith('FAKE78'):
        vorher = len(hb[tid]); dazu(hb[tid], x.get('name')); herkunft['ProsperoStore'] += len(hb[tid]) > vorher
prospero_ids = set(hb)
jl = collections.defaultdict(list)
for x in json.load(open(jobees, encoding='utf-8')).get('apps', []):
    ids = set()
    for f in x.get('files') or []:
        ids |= set(ID.findall((f.get('name') or '') + ' ' + (f.get('url') or '').rsplit('/', 1)[-1]))
    if len(ids) == 1:
        tid = ids.pop()
        if tid not in prospero_ids and tid not in offiziell and not tid.startswith('FAKE78'): dazu(jl[tid], x.get('name'))
for tid, namen in jl.items():
    for n in namen: vorher = len(hb[tid]); dazu(hb[tid], n); herkunft['JobeesLair'] += len(hb[tid]) > vorher
for z in open(homebrew, encoding='utf-8'):
    if z.startswith('#') or not z.strip(): continue
    tid, namen = z.rstrip('\n').split('\t')[:2]
    if not ID.fullmatch(tid) or tid.startswith('FAKE78'): continue
    for n in namen.split(' | '): vorher = len(hb[tid]); dazu(hb[tid], n); herkunft['Rückmeldungen'] += len(hb[tid]) > vorher

eintraege = {}   # (Präfix, Nummer) -> [art, name1, name2]
for tid, n in offiziell.items(): eintraege[(tid[:4], int(tid[4:]))] = [1, n, '']
for tid, namen in hb.items():
    if not namen: continue
    k = (tid[:4], int(tid[4:]))
    if k in eintraege: eintraege[k] = [3, eintraege[k][1], namen[0]]            # Homebrew auf offizieller Nummer
    else: eintraege[k] = [2, namen[0], namen[1] if len(namen) > 1 else '']
praefixe = sorted({k[0] for k in eintraege})
assert len(praefixe) <= 127                      # 0x7F = Präfix nur in der Server-Liste (kern_titel.c)
pnr = {p: i for i, p in enumerate(praefixe)}

def c_text(s):
    o = []
    for x in s.encode('utf-8'):
        if x in (0x22, 0x5c): o.append('\\' + chr(x))
        elif 0x20 <= x < 0x7f: o.append(chr(x))
        else: o.append('\\%03o' % x)
    return ''.join(o)

namen, versatz, groesse = [], {}, 1
def ablegen(s):
    global groesse
    if not s: return 0
    if s not in versatz:
        versatz[s] = groesse; groesse += len(s.encode('utf-8')) + 1; namen.append(s)
    return versatz[s]
zeilen = []
for k in sorted(eintraege, key=lambda k: (pnr[k[0]], k[1])):
    art, n1, n2 = eintraege[k]
    zeilen.append((pnr[k[0]], k[1], art, ablegen(n1), ablegen(n2)))
assert groesse < (1 << 20)
hb_n = sum(1 for z in zeilen if z[2] != 1)
with open(ziel, 'w', encoding='utf-8', newline='\n') as f:
    f.write('/* PS5 Cleanup - eingebaute Namensliste (ERZEUGT von kern/namensliste/titelliste_bauen.py - nicht von Hand ändern)\n')
    f.write(' * Offizielle Nummern: andshrew/PlayStation-Titles (MIT-Lizenz, Copyright (c) 2022 andshrew).\n')
    f.write(' * Homebrew: ProsperoStore-Katalog und JobeesLair-Katalog (beide GPL-3.0-or-later) sowie die Rückmeldungen\n')
    f.write(' * (kern/namensliste/titel_homebrew.tsv).\n')
    f.write(f' * {len(zeilen)} Einträge, davon {hb_n} mit Homebrew. art: 1 offiziell, 2 Homebrew, 3 Homebrew auf offizieller Nummer. */\n')
    f.write('#ifndef KERN_TITEL_LISTE_H\n#define KERN_TITEL_LISTE_H\n')
    f.write('static const char *const TL_PRE[] = { ' + ', '.join(f'"{p}"' for p in praefixe) + ' };\n')
    f.write(f'#define TL_PRE_N {len(praefixe)}\n')
    # 8 Byte je Eintrag: a = Nummer (17 Bit) | Präfix (7) | art (2); b = Versatz des ersten Namens. Zweitnamen (selten) in TL2.
    f.write('typedef struct { unsigned int a, b; } tl_eintrag;\n')
    f.write('#define TL_SCHLUESSEL(e) ((e).a & 0xFFFFFFu)\n#define TL_ART(e) (((e).a >> 24) & 3u)\n#define TL_N1(e) ((e).b)\n')
    f.write(f'#define TL_N {len(zeilen)}\n')
    f.write('static const tl_eintrag TL[TL_N] = {\n')
    def pack(z):
        pre, nr, art, n1, n2 = z
        assert nr < (1 << 17)
        return '{%du,%du},' % (nr | pre << 17 | art << 24, n1)
    for i in range(0, len(zeilen), 6):
        f.write(' ' + ' '.join(pack(z) for z in zeilen[i:i + 6]) + '\n')
    f.write('};\n')
    zw = [z for z in zeilen if z[4]]
    f.write(f'#define TL2_N {len(zw)}\n')
    f.write('static const tl_eintrag TL2[TL2_N + 1] = {\n')   # a = Schlüssel, b = Versatz des Zweitnamens
    for i in range(0, len(zw), 6):
        f.write(' ' + ' '.join('{%du,%du},' % (z[1] | z[0] << 17, z[4]) for z in zw[i:i + 6]) + '\n')
    f.write(' {0u,0u}\n};\n')
    f.write('static const char TL_NAMEN[] = "\\0"\n')
    for n in namen: f.write(f'  "{c_text(n)}\\0"\n')
    f.write(';\n#endif\n')
print(f'{ziel}: {len(zeilen)} Einträge, {hb_n} mit Homebrew ({dict(herkunft)}), {len(praefixe)} Präfixe, {groesse} Byte Namen')
