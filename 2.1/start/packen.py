# PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE)
# packen.py - NEU 2.0 (29.12.2026): eine Datei für die Startdatei packen (Aufbau in start/gepackt.h). Aufruf: python3 packen.py <quelle> <ziel>
# Geprüft wird das Ergebnis danach mit demselben Auspacker, der auf der PS5 läuft (start/bauen_release.sh, gepackt_pruefen.c).
import hashlib, lzma, struct, sys
LC, LP, PB = 3, 0, 2
d = open(sys.argv[1], "rb").read()
if not d: sys.exit("Fehler: leere Datei " + sys.argv[1])
c = lzma.compress(d, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "dict_size": 1 << 26, "lc": LC, "lp": LP, "pb": PB, "nice_len": 273}])
r = struct.pack("<QQ", 56 + len(c), len(d)) + bytes([LC + 9 * (LP + 5 * PB)]) + bytes(7) + hashlib.sha256(d).digest() + c
open(sys.argv[2], "wb").write(b"PS5CGP1\n" + hashlib.sha256(r).digest() + r)
print("gepackt: %s %d -> %d Byte" % (sys.argv[1].rsplit("/", 1)[-1], len(d), len(r) + 40))
