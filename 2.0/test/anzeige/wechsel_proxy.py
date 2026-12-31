#!/usr/bin/env python3
# PS5 Cleanup 2.0 - Test (lauf_anzeige.sh 5c, Pruefung 771 P2-1): steht zwischen TV-App und Hintergrund. Sobald die Datei <signal> da ist, geht alles
# an den ZWEITEN Hintergrund (wie nach einem Neustart: neuer Schluessel, andere Nummern); dessen erster Stand kommt erst nach 3 s. In dieser Zeit
# darf die TV-App keinen Befehl mit dem neuen Schluessel schicken - er gehoerte zu einer Seite, die sie noch nicht kennt.
#   wechsel_proxy.py <port> <port1> <port2> <signal> <protokoll>
import os, re, socket, sys, threading, time
P, P1, P2, SIG, LOG = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4], open(sys.argv[5], "w", buffering=1)
sperre = threading.Lock(); schluessel = {}; stand2 = [False]   # Schluessel -> welcher Hintergrund ihn vergab; stand2: erster Stand des zweiten ist ausgeliefert
def lies(s):
    d = b""
    while b"\r\n\r\n" not in d:
        x = s.recv(65536)
        if not x: return d
        d += x
    k, r = d.split(b"\r\n\r\n", 1); m = re.search(rb"(?i)content-length: *(\d+)", k); n = int(m[1]) if m else 0
    while len(r) < n:
        x = s.recv(65536)
        if not x: break
        r += x
    return k + b"\r\n\r\n" + r
def einer(c):
    try:
        d = lies(c)
        if not d: return
        zwei = os.path.exists(SIG); u = socket.create_connection(("127.0.0.1", P2 if zwei else P1), 10); u.settimeout(0.1); u.sendall(d)
        a = b""; ende = time.time() + 30
        while time.time() < ende:
            if not zwei and os.path.exists(SIG): u.close(); return   # der erste Hintergrund ist weg: offene Anfragen brechen ab
            try: x = u.recv(65536)
            except socket.timeout: continue
            if not x: break
            a += x
        u.close(); zeile = d.split(b"\r\n", 1)[0].decode("latin1"); k = re.search(r"[?&]k=([0-9a-zA-Z]+)", zeile); k = k[1] if k else ""
        st = a.split(b" ", 2)[1:2]; st = st[0].decode() if st else "?"
        m = re.search(rb'name="k" content="([0-9a-zA-Z]{16})"', a)
        if m: schluessel[m[1].decode()] = 2 if zwei else 1
        if zwei and zeile.startswith("GET /zustand") and schluessel.get(k) == 2 and st == "200":
            with sperre: erst = not stand2[0]
            if erst: time.sleep(3)
            c.sendall(a); stand2[0] = True
            if erst: LOG.write("STAND2\n")
            return
        if zeile.startswith("POST /befehl"):
            LOG.write("BEFEHL k%d %s %s %s\n" % (schluessel.get(k, 0), "nach" if stand2[0] else "vor" if zwei else "eins", st, d.split(b"\r\n\r\n", 1)[1].decode("utf-8", "replace")[:120]))
        c.sendall(a)
    except OSError as e: LOG.write("FEHLER %s\n" % e)
    finally: c.close()
s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(("127.0.0.1", P)); s.listen(32); print("bereit", flush=True)
while True:
    c, _ = s.accept(); threading.Thread(target=einer, args=(c,), daemon=True).start()
