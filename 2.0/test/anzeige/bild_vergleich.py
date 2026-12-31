#!/usr/bin/env python3
# PS5 Cleanup 1.3 (Plan S7): Bildvergleich TV-App gegen die heutige App - ohne PIL (in WSL nicht vorhanden).
# Aufruf: bild_vergleich.py <Ordner> [n:x0-x1,y0-y1 ...]
#   vergleicht <Ordner>/ref_<n>.bmp (die App, als Hintergrund) mit anz_<n>.bmp (die TV-App). Immer ausgenommen ist die Versions-Pille unten
#   rechts (Bauzeit). Weitere Ausnahmen je Bild (z. B. durchlaufende Hinweise, deren Zeitpunkt sich unterscheidet) als n:x0-x1,y0-y1.
# Ausgabe je Bild "OK" oder "FAIL", am Ende "FAIL=<Anzahl>". Rückgabe 0 nur ohne FAIL.
import glob, os, struct, sys

def lesen(p):
    d = open(p, 'rb').read()
    if d[:2] != b'BM': raise ValueError('keine BMP-Datei')
    off = struct.unpack_from('<I', d, 10)[0]
    w, h = struct.unpack_from('<ii', d, 18)
    bpp = struct.unpack_from('<H', d, 28)[0]
    if bpp not in (24, 32): raise ValueError('%d Bit je Pixel' % bpp)
    zeile = ((w * bpp + 31) // 32) * 4
    return w, abs(h), h > 0, bpp // 8, zeile, off, d

def pixel(b, x, y):
    w, h, unten, bp, zeile, off, d = b
    yy = h - 1 - y if unten else y
    i = off + yy * zeile + x * bp
    return d[i:i + 3]

PILLE = (1250, 1840, 980, 1040)   # 24.11.2026: Kennzeichnung "ELF 00b7 " / "App 00b7 " vor der Version macht die Pille ~60 Pixel breiter; 23.11.2026: Bauzeit mit Sekunden (__TIME__) - die Pille ist je nach Ziffern bis 20 Pixel breiter
ordner = sys.argv[1]
ausnahmen = {}
for a in sys.argv[2:]:
    n, r = a.split(':'); xs, ys = r.split(',')
    x0, x1 = map(int, xs.split('-')); y0, y1 = map(int, ys.split('-'))
    ausnahmen.setdefault(n, []).append((x0, x1, y0, y1))
fail = 0; gesehen = 0
for r in sorted(glob.glob(os.path.join(ordner, 'ref_*.bmp'))):
    n = os.path.basename(r)[4:-4]; z = os.path.join(ordner, 'anz_%s.bmp' % n)
    if not os.path.exists(z): print('FAIL Bild %s: TV-App-Bild fehlt' % n); fail += 1; continue
    gesehen += 1
    try: R = lesen(r); Z = lesen(z)
    except Exception as e: print('FAIL Bild %s: %s' % (n, e)); fail += 1; continue
    if R[:2] != Z[:2]: print('FAIL Bild %s: Größe %sx%s statt %sx%s' % (n, Z[0], Z[1], R[0], R[1])); fail += 1; continue
    aus = [PILLE] + ausnahmen.get(n, [])
    anders = 0; bx0 = by0 = 10**9; bx1 = by1 = -1
    w, h = R[0], R[1]
    def reihe(b, y):
        yy = b[1] - 1 - y if b[2] else y
        i = b[5] + yy * b[4]; return b[6][i:i + b[0] * b[3]]
    for y in range(h):
        if R[3] == Z[3] and reihe(R, y) == reihe(Z, y): continue   # ganze Zeile gleich
        for x in range(w):
            if pixel(R, x, y) == pixel(Z, x, y): continue
            if any(a[0] <= x <= a[1] and a[2] <= y <= a[3] for a in aus): continue
            anders += 1; bx0 = min(bx0, x); bx1 = max(bx1, x); by0 = min(by0, y); by1 = max(by1, y)
    if anders: print('FAIL Bild %s: %d Pixel anders (Bereich %d,%d - %d,%d)' % (n, anders, bx0, by0, bx1, by1)); fail += 1
    else: print('OK   Bild %s: gleich (ohne Versions-Pille%s)' % (n, ' und %d Ausnahme(n)' % (len(aus) - 1) if len(aus) > 1 else ''))
if not gesehen: print('FAIL keine Bilder in %s' % ordner); fail += 1
print('FAIL=%d' % fail)
sys.exit(1 if fail else 0)
