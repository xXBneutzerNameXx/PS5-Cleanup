#!/usr/bin/env python3
# PS5 Cleanup 2.0 (F-041, 29.12.2026): Raster der Aufnahmen. "anlegen <Baum> <n>" legt n Bildschirmfotos an (links rot, rechts grün, je mit eigenem
# Streifen); "zaehlen <n> <Bild ...>" zählt in den Bildschirmbildern (BMP, ohne Endung) die Felder, in denen das Bild wirklich zu sehen ist.
import base64, os, random, struct, sys, zlib
# Sonys Vorschaubild (thumbnails/.../<Datei>.jpeg, einfaches JPEG): links rot, rechts gruen, 256 x 144
JPG = base64.b64decode('/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAA0JCgsKCA0LCgsODg0PEyAVExISEyccHhcgLikxMC4pLSwzOko+MzZGNywtQFdBRkxOUlNSMj5aYVpQYEpRUk//2wBDAQ4ODhMREyYVFSZPNS01T09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT0//wAARCACQAQADASIAAhEBAxEB/8QAFQABAQAAAAAAAAAAAAAAAAAAAAX/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QAGAEBAQEBAQAAAAAAAAAAAAAAAAQHBQb/xAAUEQEAAAAAAAAAAAAAAAAAAAAA/9oADAMBAAIRAxEAPwCCA5j3IAAAAAAAAAAAAAC6AgY2AAAAAAAAAAAAAAhAL2yAAAAAAAAAAAAAALoCBjYAAAAAAAAAAAAACEAvbIAAAAAAAAAAAAAAugIGNgAAAAAAAAAAAAAIQC9sgAAAAAAAAAAAAAC6AgY2AAAAAAAAAAAAAAhAL2yAAAAAAAAAAAAAALoCBjYAAAAAAAAAAAAACEAvbIAAAAAAAAAAAAAAugIGNgAAAAAAAAAAAAAIQC9sgAAAAAAAAAAAAAC6AgY2AAAAAAAAAAAAAAhAL2yAAAAAAAAAAAAAALoCBjYAAAAAAAAAAAAACEAvbIAAAAAAAAAAAAAAugIGNgAAAAAAAAAAAAAP/9k=')
def png(p, nr):
    w, h = 512, 288; z = bytearray(); rnd = random.Random(nr)   # Rauschen im Blau: gut 100 KB je Bild, damit "Echtes Spiel" die erste Kachel ist
    for y in range(h):
        blau = 200 if y < 12 and (nr >> (y // 3)) & 1 else 20
        z += b'\0'
        for x in range(w): z += bytes((220, 20, min(255, blau + rnd.randrange(50))) if x < w // 2 else (20, 200, min(255, blau + rnd.randrange(50))))
    def st(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + st(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + st(b'IDAT', zlib.compress(bytes(z), 9)) + st(b'IEND', b''))
def lesen(p):
    d = open(p, 'rb').read(); off = struct.unpack_from('<I', d, 10)[0]; w, h = struct.unpack_from('<ii', d, 18); bp = struct.unpack_from('<H', d, 28)[0] // 8
    z = ((w * bp * 8 + 31) // 32) * 4; H = abs(h)
    return w, H, [d[off + (H - 1 - y if h > 0 else y) * z:][:w * bp] for y in range(H)], bp
def felder(p):
    w, h, zeilen, bp = lesen(p); f = []   # Felder: Anfang x, letzte Zeile
    for y in range(0, h, 4):
        r = zeilen[y]; x = 0
        while x < w:
            def art(x): b, g, o = r[x * bp], r[x * bp + 1], r[x * bp + 2]; return 1 if o > 170 and g < 70 and b < 90 else 2 if g > 150 and o < 70 and b < 90 else 0
            if art(x) != 1: x += 3; continue
            a = x
            while x < w and art(x) == 1: x += 1
            m = x; x += 3
            while x < w and art(x) == 2: x += 1
            if 70 < m - a < 150 and 70 < x - m < 150:   # nur Rasterfelder, nicht das große Bild der Karte
                for q in f:
                    if abs(q[0] - a) < 8 and y - q[1] <= 12: q[1] = y; q[2] += 1; break
                else: f.append([a, y, 1])
    return [q for q in f if q[2] >= 8]
if sys.argv[1] == 'anlegen':
    d = sys.argv[2] + '/user/av_contents/photo/NPXS40087/PPSA55555/03b'; os.makedirs(d, exist_ok=True)
    v = d.replace('/av_contents/', '/av_contents/thumbnails/'); os.makedirs(v, exist_ok=True)
    for i in range(int(sys.argv[3])):
        n = '20261229_1609%02d_%08d.png' % (i, i); png('%s/%s' % (d, n), i + 1); open('%s/%s.jpeg' % (v, n), 'wb').write(JPG)
    sys.exit(0)
soll = int(sys.argv[2]); schlecht = 0
for p in sys.argv[3:]:
    q = p if os.path.exists(p) else p + '.bmp'; n = len(felder(q)); gut = n >= soll; schlecht += not gut
    print('%s   %s: %d Aufnahmen im Raster mit Bild (erwartet mindestens %d)' % ('OK' if gut else 'FAIL', os.path.basename(p), n, soll))
sys.exit(1 if schlecht else 0)
