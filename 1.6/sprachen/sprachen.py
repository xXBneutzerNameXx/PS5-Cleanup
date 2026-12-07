#!/usr/bin/env python3
# NEU 1.5 (da_Chris86 01.12.2026: Spanisch und Portugiesisch; Protokoll bleibt Englisch): Wörterbuch für die Bedienung.
#   python3 sprachen/sprachen.py sammeln  - alle englischen Texte aus T("de","en") / TW(...) (Tabellen) und L/LF("de","en") (Browserseite) holen,
#                                           neue Texte mit leerer Übersetzung an es.tsv / pt.tsv anhängen (nichts wird überschrieben)
#   python3 sprachen/sprachen.py bauen    - kern/sprachen_tab.h erzeugen (sortiert, für die Suche in sp_wort) und
#                                           app/sprachen_web.js (dasselbe Wörterbuch für die Browserseite)
#   python3 sprachen/sprachen.py pruefen  - nur prüfen (Platzhalter %d/%s ..., doppelte Einträge), Rückgabe 1 bei Fehler
# Format der .tsv: je Zeile  englischer Text <TAB> Übersetzung  - beide so geschrieben wie im C-Quelltext (\n, \", \\).
# Leere Übersetzung = noch offen (die App zeigt dann Englisch). Zeilen mit # am Anfang sind Bemerkungen.
# Schlüssel ist der ENGLISCHE Text: er steht in jedem T(...) und ist für Übersetzer verständlicher als der deutsche.
import os, re, sys, json
Q = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SPR = ['es', 'pt']
QUELLEN = ['kern', 'app']
AUSLASSEN = {'probelauf', 'fremd', 'ps5app_alt'}

def zerlege(s):
    """Tokens ohne Kommentare: (art, text)  art: s = Zeichenkette (Rohtext ohne Anführungszeichen), i = Name, p = Zeichen"""
    i, n, out = 0, len(s), []
    while i < n:
        c = s[i]
        if s.startswith('/*', i): j = s.find('*/', i + 2); i = n if j < 0 else j + 2; continue
        if s.startswith('//', i): j = s.find('\n', i); i = n if j < 0 else j; continue
        if c in ' \t\r\n': i += 1; continue
        # NEU 1.5: Regex-Literal der Browserseite (z. B. /[&<>"']/g) überspringen - sonst hält der Zerleger " oder ' darin für den Anfang
        # einer Zeichenkette, und alle Texte danach fehlen im Wörterbuch. Ein / gilt als Regex, wenn davor kein Wert steht (wie in JS).
        if c == '/' and (not out or out[-1][0] == 'p' and out[-1][1] in '(,=:[!&|?{};+-*%<>~^' or out[-1] in (('i', 'return'), ('i', 'typeof'))):
            j = i + 1; klasse = False
            while j < n and s[j] != '\n' and (klasse or s[j] != '/'):
                if s[j] == '\\': j += 1
                elif s[j] == '[': klasse = True
                elif s[j] == ']': klasse = False
                j += 1
            if j < n and s[j] == '/':
                j += 1
                while j < n and s[j].isalpha(): j += 1
                out.append(('r', s[i:j])); i = j; continue
        if c == '"' or c == "'":
            j = i + 1
            while j < n and s[j] != c: j += 2 if s[j] == '\\' else 1
            out.append(('s' if c == '"' else 'c', s[i + 1:j])); i = j + 1; continue
        m = re.match(r'[A-Za-z_]\w*', s[i:i + 80])
        if m: out.append(('i', m.group())); i += len(m.group()); continue
        out.append(('p', c)); i += 1
    return out

def paare(toks, namen):
    """findet NAME( "a" "b" , "c" ) mit reinen Zeichenketten - liefert (de, en) als Rohtext"""
    erg = []
    for k in range(len(toks) - 3):
        if toks[k][0] == 'i' and toks[k][1] in namen and toks[k + 1] == ('p', '('):
            j = k + 2; de = []
            while j < len(toks) and toks[j][0] == 's': de.append(toks[j][1]); j += 1
            if not de or toks[j] != ('p', ','): continue
            j += 1; en = []
            while j < len(toks) and toks[j][0] == 's': en.append(toks[j][1]); j += 1
            if not en or not (toks[j] == ('p', ')') or (toks[k][1] == 'LF' and toks[j] == ('p', ','))): continue   # LF(de, en, Werte …): NEU 1.5
            erg.append((''.join(de), ''.join(en)))
    return erg

def roh_zu_bytes(r):
    """C-Rohtext -> Bytes wie zur Laufzeit (für die Sortierung wie strcmp)"""
    b = bytearray(); i = 0; e = r.encode('utf-8')
    while i < len(e):
        c = e[i]
        if c == 0x5c and i + 1 < len(e):
            d = chr(e[i + 1]); i += 2
            if d == 'n': b.append(10)
            elif d == 't': b.append(9)
            elif d == 'r': b.append(13)
            elif d == '0': b.append(0)
            elif d == 'x':
                m = re.match(rb'[0-9a-fA-F]+', e[i:]); b.append(int(m.group(), 16) & 255); i += len(m.group())
            else: b.append(ord(d))
        else: b.append(c); i += 1
    return bytes(b)

def sammeln_texte():
    gef = {}
    for d in QUELLEN:
        for root, dirs, files in os.walk(os.path.join(Q, d)):
            dirs[:] = [x for x in dirs if x not in AUSLASSEN]
            for f in sorted(files):
                p = os.path.join(root, f)
                if f.endswith(('.c', '.h')):
                    for de, en in paare(zerlege(open(p, encoding='utf-8', errors='replace').read()), {'T', 'TW'}):   # SA() wird nie übersetzt (Antworten mit Code fürs Protokoll)
                        gef.setdefault(en, os.path.relpath(p, Q))
                    # NEU 1.5: Anfangs-/Teiltexte, mit denen kern_art.c einen Eintrag erkennt - beg(t, "de", "en") / hat(t, "de", "en").
                    # Sie müssen dieselbe Übersetzung haben wie der Anfang des ganzen Textes, sonst erkennt es in es/pt den Eintrag nicht
                    for de, en in re.findall(r'\b(?:beg|hat)\(\w+, "((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)"\)', open(p, encoding='utf-8', errors='replace').read()):
                        gef.setdefault(en, os.path.relpath(p, Q))
                elif f.endswith('.html'):
                    for de, en in paare(zerlege(open(p, encoding='utf-8', errors='replace').read()), {'L', 'LF'}):
                        gef.setdefault(en, os.path.relpath(p, Q))
    return gef

def lies(spr):
    p = os.path.join(Q, 'sprachen', spr + '.tsv'); d = {}; reihe = []
    if os.path.exists(p):
        for z in open(p, encoding='utf-8').read().split('\n'):
            if not z or z.startswith('#'): continue
            a, _, b = z.partition('\t')
            if a not in d: reihe.append(a)
            d[a] = b
    return d, reihe

PLATZ = re.compile(r'%(?:%|[-+ #0]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:ll|l|z|h|hh|j|t)?[diouxXcsSfFeEgGp])')
def pruefe(spr, d):
    fehler = []
    for en, ue in d.items():
        if not ue: continue
        a = [x for x in PLATZ.findall(en) if x != '%%']; b = [x for x in PLATZ.findall(ue) if x != '%%']
        if a != b: fehler.append(f'{spr}: Platzhalter passen nicht ({a} / {b}): {en[:70]}')
        if sorted(re.findall(r'\{\d\}', en)) != sorted(re.findall(r'\{\d\}', ue)): fehler.append(f'{spr}: Platzhalter {{n}} passen nicht: {en[:70]}')   # NEU 1.5: LF() der Browserseite
        if re.search(r'(?<!\\)"', ue): fehler.append(f'{spr}: Anführungszeichen ohne \\ in: {ue[:70]}')
        if '\t' in ue: fehler.append(f'{spr}: Tabulator in der Übersetzung: {en[:70]}')
    return fehler

def main():
    was = sys.argv[1] if len(sys.argv) > 1 else 'pruefen'
    if was == 'sammeln':
        gef = sammeln_texte()
        for spr in SPR:
            d, reihe = lies(spr)
            neu = [en for en in sorted(gef, key=lambda x: (gef[x], x)) if en not in d]
            weg = [en for en in reihe if en not in gef]   # nicht mehr im Quelltext: entfernen (die Übersetzung wird nicht mehr gebraucht)
            p = os.path.join(Q, 'sprachen', spr + '.tsv')
            with open(p, 'w', encoding='utf-8', newline='\n') as f:
                for en in reihe:
                    if en in gef: f.write(en + '\t' + d[en] + '\n')
                for en in neu: f.write(en + '\t\n')
            if weg: print(f'{spr}: {len(weg)} Texte nicht mehr im Quelltext - entfernt')
            offen = sum(1 for en in gef if not (d.get(en) or ''))
            print(f'{spr}: {len(gef)} Texte im Quelltext, {len(neu)} neu angehängt, offen (ohne Übersetzung) {offen}')
        return 0
    fehler = []
    tab = {}
    for spr in SPR:
        d, _ = lies(spr); fehler += pruefe(spr, d)
        for en, ue in d.items():
            if ue: tab.setdefault(en, {})[spr] = ue
    if fehler:
        print('\n'.join(fehler[:50])); print(f'{len(fehler)} Fehler'); return 1
    if was == 'pruefen': print(f'ok, {len(tab)} übersetzte Texte'); return 0
    zeilen = sorted(tab.items(), key=lambda kv: roh_zu_bytes(kv[0]))
    h = ['/* ERZEUGT von sprachen/sprachen.py bauen - nicht von Hand ändern (Quelle: sprachen/es.tsv, sprachen/pt.tsv) */',
         '/* je Zeile: Englisch (Schlüssel, sortiert wie strcmp), Spanisch, Portugiesisch - NULL = noch nicht übersetzt */',
         'static const char *const SP_TAB[][3] = {']
    for en, u in zeilen:
        es = u.get('es'); pt = u.get('pt')
        h.append('    { "%s", %s, %s },' % (en, '"%s"' % es if es else 'NULL', '"%s"' % pt if pt else 'NULL'))
    if not zeilen: h.append('    { "", NULL, NULL },')
    h.append('};')
    h.append('#define SP_TAB_N %d' % len(zeilen))
    open(os.path.join(Q, 'kern', 'sprachen_tab.h'), 'w', encoding='utf-8', newline='\n').write('\n'.join(h) + '\n')
    # Browserseite: { "es": { "english": "español" }, "pt": {...} }
    w = {spr: {} for spr in SPR}
    for en, u in zeilen:
        for spr in SPR:
            if u.get(spr): w[spr][roh_zu_bytes(en).decode('utf-8')] = roh_zu_bytes(u[spr]).decode('utf-8')
    open(os.path.join(Q, 'sprachen', 'sprachen_web.json'), 'w', encoding='utf-8', newline='\n').write(json.dumps(w, ensure_ascii=False, separators=(',', ':')))
    print(f'gebaut: {len(zeilen)} Texte (es {sum(1 for _,u in zeilen if "es" in u)}, pt {sum(1 for _,u in zeilen if "pt" in u)})')
    return 0

if __name__ == '__main__': sys.exit(main())
