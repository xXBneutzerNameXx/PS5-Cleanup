#!/usr/bin/env python3
# PS5 Cleanup - Nachbau einer echten Konsole am PC (da_Chris86 31.12.2026 15:42: "Kannst du meine konsolen nicht am pc nachbauen ?")
#   nachbau_baum.py bauen <mitschnitt.txt> <sicherung> <ziel>     Ordner, Namen und Größen aus dem Mitschnitt und der Sicherung; Inhalt nur,
#                                                                 wo PS5 Cleanup ihn liest (Sonys Listen, Trophäen, Namen, Kachelbilder)
#   nachbau_baum.py pruefen <sicherung> <ziel>                    kein echter Kontoname, keine Account-ID, keine Kontonummer mehr im Nachbau
# Alles andere ist ein Platzhalter mit richtiger Größe und eigener Marke am Anfang (Spiele, Aufnahmen, Spielstände, Lizenzen, Nachrichten,
# Browserdaten): 0 Byte Platz auf der Platte, aber jede Datei ist unterscheidbar - eine Verwechslung beim Zurückholen fällt auf.
# Kontonamen, Account-IDs und Kontonummern werden durch erfundene gleicher Länge ersetzt. Der Nachbau bleibt lokal, nie in git.
import collections, hashlib, os, re, sqlite3, struct, sys, urllib.parse
ECHT = re.compile(r"""^/system_data/priv/mms/(app|appinfo|addcont|av_content)\.db$
 |^/system_data/savedata(_prospero)?/[0-9a-f]{8}/db/user/savedata\.db$
 |^/user/home/[0-9a-f]{8}/(trophy|trophy2|np_uds|savedata_prospero_meta|savedata_prospero_for_cloud)/
 |^/user/home/[0-9a-f]{8}/license/.*\.rif$
 |^/user/(trophy|trophy2|np_uds)/
 |^/user/appmeta/ |^/system_data/priv/appmeta/
 |^/user/playgo/ |^/user/av_contents/.*\.(dat|ext|meta)$ |^/user/license/fake""", re.X)
GRENZE = 40_000_000
def lies(s, p):
    with open(s + p, "rb") as f: return f.read()
def sfo(b):
    r = {}
    if b[:4] != b"\0PSF": return r
    kt, dt, n = struct.unpack("<III", b[8:20])
    for i in range(n):
        ko, f, l, m, do = struct.unpack("<HHIII", b[20 + 16 * i:36 + 16 * i]); r[b[kt + ko:b.index(b"\0", kt + ko)].decode()] = b[dt + do:dt + do + l]
    return r
def geheimes(S):
    """Kontonummern (Ordner), Namen, Account-IDs - nur zum Ersetzen, wird nie ausgegeben"""
    K = sorted(x for x in os.listdir(S + "/user/home") if re.fullmatch("[0-9a-f]{8}", x)); N = {}; A = set()
    for k in K:
        p = "/user/home/%s/username.dat" % k
        if os.path.isfile(S + p): N[k] = lies(S, p).split(b"\0")[0]
    for d, _, f in os.walk(S):
        for x in f:
            if x.endswith(".sfo"):
                a = sfo(lies("", os.path.join(d, x))).get("ACCOUNT_ID")
                if a and a.strip(b"\0") and len(a) == 8: A.add(a)
    for z in open(S + "/_liste.tsv", encoding="utf-8", errors="replace"):
        for m in re.finditer(r"0x([0-9a-fA-F]{16})", z): A.add(struct.pack("<Q", int(m.group(1), 16)))
    for d in os.listdir(S + "/system_data") if os.path.isdir(S + "/system_data") else []:
        if d.startswith("savedata"):
            for k in K:
                p = S + "/system_data/%s/%s/db/user/savedata.db" % (d, k)
                if os.path.isfile(p):
                    c = sqlite3.connect("file:%s?mode=ro&immutable=1" % urllib.parse.quote(p), uri=True)
                    for (v,) in c.execute("select distinct account_id from savedata"):
                        if isinstance(v, int) and v: A.add(struct.pack("<q", v))
                        elif isinstance(v, str) and re.fullmatch(r"(0x)?[0-9a-fA-F]{16}", v): A.add(struct.pack("<Q", int(v, 16)))
                    c.close()
    return K, N, sorted(A)
def paare(S):
    K, N, A = geheimes(S); P = []
    for i, k in enumerate(K):   # Reihenfolge bleibt (Verzeichnisse der Datenbanken sind sortiert)
        neu = "1000000%d" % (i + 1); P += [(k.encode(), neu.encode())]
        for fm in ("<I", ">I"): P.append((struct.pack(fm, int(k, 16)), struct.pack(fm, int(neu, 16))))
        if str(int(k, 16)) != k and len(str(int(k, 16))) == len(str(int(neu, 16))): P.append((str(int(k, 16)).encode(), str(int(neu, 16)).encode()))
        n = N.get(k)
        if n and len(n) >= 3: P.append((n, (b"Testkonto%d" % (i + 1) + b"_" * 40)[:len(n)]))
    for i, a in enumerate(A):
        v = struct.unpack("<Q", a)[0]; w = 0x1111111111111111 + i
        P += [(a, struct.pack("<Q", w)), (a[::-1], struct.pack(">Q", w)), (b"%016x" % v, b"%016x" % w), (b"%016X" % v, b"%016X" % w)]
        if len(str(v)) >= 15: P.append((str(v).encode(), str(w).encode().rjust(len(str(v)), b"1")[-len(str(v)):]))
    return sorted(set(P), key=lambda x: -len(x[0])), K
def ersetze(b, P):
    for a, n in P:
        assert len(a) == len(n); b = b.replace(a, n)
    return b
def mitschnitt(f):
    """alle Ordner und Dateien, die PS5 Cleanup auf der Konsole gesehen hat: {pfad: (art, größe)}"""
    E = {}; akt = None; q = urllib.parse.unquote
    for z in open(f, encoding="utf-8", errors="replace"):
        t = z.rstrip("\n").split(" ")
        if t[0] == "L": akt = q(t[3]).rstrip("/") if t[1] == "226" else None; akt is not None and E.setdefault(akt or "/", ("d", 0))
        elif t[0] == "." and akt is not None and len(t) >= 4:
            n = q(" ".join(t[3:]))
            if n not in (".", ".."): E[akt + "/" + n] = ("l" if t[1][1] == "l" else t[1][0], int(t[2]))
        elif t[0] != ".": akt = None
    return E
def bauen(MIT, S, Z):
    P, K = paare(S); E = mitschnitt(MIT); aus_s = 0
    for z in open(S + "/_liste.tsv", encoding="utf-8", errors="replace"):
        t = z.rstrip("\n").split("\t")
        if len(t) >= 3 and t[0] in "df" and t[1] not in E: E[t[1]] = (t[0], int(t[2] or 0)); aus_s += 1
    if os.path.isdir(Z): sys.exit("Ziel gibt es schon: " + Z)
    zahl = collections.Counter()
    for p in sorted(E):
        art, gr = E[p]; q = Z + ersetze(p.encode("utf-8", "surrogatepass"), P).decode("utf-8", "surrogatepass")
        if art == "d": os.makedirs(q, exist_ok=True); zahl["Ordner"] += 1; continue
        if art == "l": zahl["Verknüpfung (weggelassen)"] += 1; continue
        os.makedirs(os.path.dirname(q), exist_ok=True); b = None; s = S + p
        if ECHT.match(p) and gr <= GRENZE and os.path.isfile(s): b = ersetze(lies("", s), P)
        if p.endswith("/username.dat"): b = (b"Testkonto%d" % (K.index(p.split("/")[3]) + 1)).ljust(17, b"\0") if p.split("/")[3] in K else None
        with open(q, "wb") as f:
            if b is not None: f.write(b); zahl["mit Inhalt"] += 1
            else:
                m = b"PS5C-NACHBAU " + hashlib.sha256(p.encode("utf-8", "surrogatepass")).hexdigest().encode() + b"\n"; f.write(m[:gr]); f.truncate(gr); zahl["Platzhalter"] += 1
    for d, _, f in os.walk(Z):   # nach dem Ersetzen: Verzeichnisse der Datenbanken neu ordnen, jede muss heil sein
        for x in f:
            if x.endswith(".db") and open(os.path.join(d, x), "rb").read(6) == b"SQLite":
                c = sqlite3.connect(os.path.join(d, x)); c.create_collation("x", lambda a, b: 0)
                try: c.execute("reindex"); c.commit(); r = c.execute("pragma integrity_check").fetchone()[0]
                except Exception as e: r = str(e)
                c.close(); zahl["Datenbank heil" if r == "ok" else "DATENBANK KAPUTT: " + r[:60]] += 1
    print("aus der Sicherung ergänzt:", aus_s); [print("%7d %s" % (n, k)) for k, n in sorted(zahl.items())]
def pruefen(S, Z):
    P, K = paare(S); fund = collections.Counter(); n = 0; lang = [(a, b) for a, b in P if len(a) >= 8]
    for d, o, f in os.walk(Z):
        for x in o + f:
            if any(a in x.encode("utf-8", "surrogatepass") for a, _ in lang): fund["Name eines Ordners oder einer Datei"] += 1
        for x in f:
            p = os.path.join(d, x)
            with open(p, "rb") as h: b = h.read(GRENZE)
            n += 1
            if b[:13] == b"PS5C-NACHBAU ": continue
            if any(a in b for a, _ in lang): fund[re.sub(r"\d{5,}", "#", p[len(Z):])[:80]] += 1
    print("%s %d Dateien durchgesehen, echte Namen oder Nummern: %d" % ("FAIL" if fund else "OK  ", n, sum(fund.values())), dict(fund.most_common(8))); sys.exit(1 if fund else 0)
if __name__ == "__main__":
    if sys.argv[1] == "bauen": bauen(*sys.argv[2:5])
    elif sys.argv[1] == "pruefen": pruefen(*sys.argv[2:4])
