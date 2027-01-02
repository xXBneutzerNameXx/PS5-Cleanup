# PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE)
# auspacken.py - NEU 29.12.2026: eine fertige Startdatei prüfen. Schreibt sie samt ausgepackter Teile (Hintergrund, App, libc) nach <ziel>, damit sich ihr
# Inhalt weiter durchsuchen lässt (Bereitstellungs-Skripte, Prüfung vor der Veröffentlichung). Aufruf: python3 auspacken.py <elf> <ziel>
import hashlib, lzma, struct, sys
d = open(sys.argv[1], "rb").read(); aus = [d]; p = 0; M = b"PS5CGP1\n"
while (p := d.find(M, p)) >= 0:
    l = struct.unpack_from("<Q", d, p + 40)[0] if p + 96 < len(d) else 0
    if 56 < l <= len(d) - p - 40 and hashlib.sha256(d[p + 40:p + 40 + l]).digest() == d[p + 8:p + 40]:   # nur Stellen mit gültiger Prüfsumme sind Teile
        g, e = struct.unpack_from("<QB", d, p + 48)
        z = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1, "dict_size": 1 << 28, "lc": e % 9, "lp": e // 9 % 5, "pb": e // 45}])
        t = z.decompress(d[p + 96:p + 40 + l], g)
        if len(t) != g or hashlib.sha256(t).digest() != d[p + 64:p + 96]: sys.exit("FEHLER: Teil ab Byte %d ist beschädigt" % p)
        print("Teil ab Byte %d: %d Byte, SHA-256 %s" % (p, g, hashlib.sha256(t).hexdigest())); aus.append(t)
    p += 8
if len(aus) != 4: sys.exit("FEHLER: %d statt 3 heile Teile - beschädigt oder eine Fassung vor 2.0" % (len(aus) - 1))
open(sys.argv[2], "wb").write(b"".join(aus))
