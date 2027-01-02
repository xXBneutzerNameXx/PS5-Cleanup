#!/usr/bin/env python3
# PS5 Cleanup - prüft von außen, was test_nachbau am Nachbau angerichtet hat (nichts davon stammt aus dem Programm selbst außer der Auswahl):
#   nachbau_pruefen.py <vorlage> <arbeitsordner> <programm> <art loeschen|rund> <startwert ab> <anzahl> <gleichzeitig>
# loeschen: weg darf nur sein, was gewählt war (oder der leere Ordner darüber, bzw. bei einer Kachel ihre eigenen Sony-Ordner); alles andere muss Byte für
#           Byte gleich sein; in Sonys Spielstand-Listen dürfen nur die Zeilen gewählter Titel fehlen. rund: danach muss alles Gesicherte wieder da und
#           gleich sein (was PS5 Cleanup nicht zum Sichern anbietet, z. B. Fehlerberichte, wird gezählt).
# GEGENPROBE=datei|inhalt|zeile: richtet nach dem Lauf absichtlich einen Schaden an - die Prüfung MUSS ihn melden.
import collections, hashlib, multiprocessing, os, re, shutil, sqlite3, subprocess, sys
from concurrent.futures import ProcessPoolExecutor
V, T, PROG, ART = sys.argv[1:5]; AB, ANZ, GL = map(int, sys.argv[5:8]); MARKE = b"PS5C-NACHBAU "
def echt(p):
    with open(p, "rb") as f: return f.read(13) != MARKE
def baum(W):
    d, f = set(), {}
    for o, od, fd in os.walk(W):
        r = o[len(W):]
        for x in od: d.add(r + "/" + x)
        for x in fd: s = os.lstat(o + "/" + x); f[r + "/" + x] = (s.st_size, s.st_mtime_ns, s.st_ino)
    return d, f
def summe(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        while (b := f.read(1 << 20)): h.update(b)
    return h.hexdigest()
VD, VF = baum(V); ECHT = {p for p in VF if echt(V + p)}
def zeilen(db):
    c = sqlite3.connect("file:%s?mode=ro" % db, uri=True)
    try: return collections.Counter(map(repr, c.execute("select * from savedata"))), [x[1] for x in c.execute("pragma table_info(savedata)")]
    finally: c.close()
def titel(db, spalten, r): return eval(r)[spalten.index("title_id")]
def kopie(W):   # Platzhalter als zweiter Name derselben Datei (schnell), alles mit Inhalt als echte Kopie
    for x in sorted(VD, key=len): os.makedirs(W + x, exist_ok=True)
    for x in VF:
        if x in ECHT: shutil.copy2(V + x, W + x)
        else: os.link(V + x, W + x)
def lauf(nr):
    D = "%s/%s_%d" % (T, ART, nr); W = D + "/w"; shutil.rmtree(D, ignore_errors=True); os.makedirs(W); kopie(W); FEHL = []
    if ART == "rund": os.makedirs(W + "/mnt/usb0")
    if os.environ.get("STOERUNG") == "aufnahmen":   # jede zweite Aufnahme fehlt in Sonys Liste (z. B. per FTP zurückkopiert)
        c = sqlite3.connect(W + "/system_data/priv/mms/av_content.db"); c.execute("delete from tbl_PhotoVideo where rowid % 2 = 0"); c.commit(); c.close()
    vd, vf = baum(W)
    try: r = subprocess.run([PROG, ART, W, str(nr)], cwd=D, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900); aus = r.stdout.decode("utf-8", "replace"); rc = r.returncode
    except subprocess.TimeoutExpired as e: aus = (e.stdout or b"").decode("utf-8", "replace"); rc = "Zeit"
    open(D + "/ausgabe.txt", "w", encoding="utf-8").write(aus); Z = aus.splitlines()
    if rc != 0 or "ENDE" not in Z: FEHL.append("Programm endete mit %s" % rc)
    FEHL += [z for z in Z if z.startswith("FEHLER") or "NICHT gewählt und trotzdem weg" in z or "ERROR: AddressSanitizer" in z or "runtime error" in z][:6]
    gew = {z[2:].rstrip("/") for z in Z if z.startswith("W /")}; kach = {z[2:] for z in Z if z.startswith("K ")}
    liegt = [z for z in Z if re.match(r"L\s+(unverändert|FEHLER)\b", z)]
    if (gp := os.environ.get("GEGENPROBE")):   # Schaden an etwas, das nicht gewählt war
        frei = sorted(p for p in vf if p in ECHT and os.path.exists(W + p) and not any(p.startswith(g + "/") or p == g for g in gew) and "/savedata.db" not in p)
        if gp == "datei": os.remove(W + frei[nr % len(frei)])
        elif gp == "inhalt":
            with open(W + next(p for p in frei if vf[p][0] > 40), "r+b") as f: f.seek(20); f.write(b"KAPUTT")
        else:
            for p in vf:
                if p.endswith("/db/user/savedata.db") and sum(zeilen(W + p)[0].values()) > 1:
                    c = sqlite3.connect(W + p); da = {g.rsplit("/", 1)[1] for g in gew}; t = [x[0] for x in c.execute("select distinct title_id from savedata") if x[0] not in da]
                    if t: c.execute("delete from savedata where title_id=?", (t[0],)); c.commit(); c.close(); break
    nd, nf = baum(W); weg = [p for p in vf if p not in nf]; wegd = [p for p in vd if p not in nd]
    def unter(p): return any(p == g or p.startswith(g + "/") for g in teile(p) if g in gew)
    def teile(p):
        s = p.split("/"); return ["/".join(s[:i]) for i in range(2, len(s) + 1)]
    def begleiter(p):
        m = re.match(r"^/(?:user/(?:app|patch|addcont|appmeta|appmeta/addcont)|system_data/priv/appmeta(?:/addcont)?)/([A-Z]{4}\d{5})(/|$)", p)
        if m and m.group(1) in kach: return True
        m = re.match(r"^/user/playgo/(?:app|patch|addcont)/[A-Z]{2}\d{4}-([A-Z]{4}\d{5})_\d\d-[A-Z0-9]{16}(/|$)", p)   # leere Ordner, die Sonys Deinstallation liegen lässt (kern_loeschen.c playgo_leer_weg)
        if m and m.group(1) in kach and p in vd: return True
        m = re.match(r"^/user/av_contents/(?:thumbnails/)?((?:photo|video)/.*?)(?:\.(?:meta|dat|ext))?$", p)   # Aufnahme: .meta/.dat/.ext und Vorschaubild
        if m:
            s = re.sub(r"\.(jxr|jpg|jpeg|png|webp)$", "", m.group(1)); return s in aufn or re.sub(r"\.[a-z0-9]+$", "", s) in aufn
        return False
    aufn = {re.sub(r"\.[a-z0-9]+$", "", g[len("/user/av_contents/"):]) for g in gew if g.startswith("/user/av_contents/")}
    ueber = {t for g in gew for t in teile(g)[:-1]}; voll = {t for q in nf for t in teile(q)[:-1]}   # Ordner über Gewähltem / Ordner, in denen noch etwas liegt
    if ART == "loeschen":
        fremd = [p for p in weg if not unter(p) and not begleiter(p)]
        if fremd: FEHL.append("NICHT GEWÄHLT UND WEG: %d, z. B. %s" % (len(fremd), fremd[:4]))
        fd = [p for p in wegd if not unter(p) and not begleiter(p) and p not in ueber and not (p.startswith("/user/av_contents/") and p not in voll)]
        if fd: FEHL.append("Ordner nicht gewählt und weg: %s" % fd[:4])
        if not liegt:
            da = [p for p in nf if unter(p)]
            if da: FEHL.append("gewählt, als gelöscht gemeldet und noch da: %d, z. B. %s" % (len(da), da[:3]))
    neu = [p for p in nf if p not in vf and not p.startswith("/mnt/usb0/")]
    if neu: FEHL.append("neue Dateien: %s" % neu[:4])
    if ART == "rund":   # was nicht in der Sicherung steht, kommt nicht zurück: eigene Zahl, kein Fehler
        si = {t for z in Z if z.startswith("S ") for t in re.sub(r"^\d+:", "", z[2:]).split("|")}
        def gesichert(p): return any(t in si for t in teile(p))
        ohne = [p for p in weg if not gesichert(p)]; fremd = [p for p in ohne if not unter(p) and not begleiter(p)]
        if fremd: FEHL.append("NICHT GEWÄHLT UND WEG: %d, z. B. %s" % (len(fremd), fremd[:4]))
        weg = [p for p in weg if gesichert(p)]; wegd = [p for p in wegd if gesichert(p)]
    if ART == "rund" and weg: FEHL.append("nach dem Zurückholen fehlen %d, z. B. %s" % (len(weg), weg[:4]))
    if ART == "rund" and [p for p in wegd if not p.startswith("/mnt/usb0")]: FEHL.append("nach dem Zurückholen fehlen Ordner: %s" % [p for p in wegd if not p.startswith("/mnt/usb0")][:4])
    dbn = 0
    for p in nf:
        if p not in vf or (nf[p] == vf[p]): continue
        if re.match(r"^/system_data/savedata(_prospero)?/[0-9a-f]{8}/db/user/savedata\.db$", p):
            a, sp = zeilen(V + p); b, _ = zeilen(W + p); ko = p.split("/")[3]; pro = "savedata_prospero" if "prospero" in p else "savedata"
            if ART == "rund":
                if a != b: FEHL.append("Spielstand-Liste nach dem Zurückholen anders: fehlt %d, zu viel %d" % (sum((a - b).values()), sum((b - a).values())))
            else:
                for r in (a - b).elements():
                    dbn += 1
                    if "/user/home/%s/%s/%s" % (ko, pro, titel(p, sp, r)) not in gew: FEHL.append("Spielstand-Liste: Zeile von %s weg, nicht gewählt" % titel(p, sp, r))
                if b - a: FEHL.append("Spielstand-Liste: %d Zeilen dazu" % sum((b - a).values()))
        elif nf[p][0] != vf[p][0] or summe(V + p) != summe(W + p): FEHL.append("Inhalt verändert: " + p)
    if ART == "rund": ein = sum(z.startswith("S ") for z in Z)
    else: ein = sum(z.startswith("E ") for z in Z)
    if not FEHL: shutil.rmtree(D, ignore_errors=True)
    return nr, FEHL, ein, len(ohne) if ART == "rund" else len(weg), dbn, len(liegt)
if __name__ == "__main__":
    vor = {p: VF[p][:2] for p in VF}; gut = 0; summen = collections.Counter(); arten = collections.Counter()
    with ProcessPoolExecutor(GL, mp_context=multiprocessing.get_context('fork')) as x:
        for nr, F, ein, weg, dbn, liegt in x.map(lauf, range(AB, AB + ANZ)):
            summen["Einträge"] += ein; summen["Dateien, die nicht sicherbar sind" if ART == "rund" else "Dateien gelöscht"] += weg; summen["Listenzeilen ausgetragen"] += dbn; summen["liegen geblieben (gemeldet)"] += liegt
            if F: print("FAIL %s %d: %s" % (ART, nr, " | ".join(F)[:700]), flush=True)
            else: gut += 1
    _, nach = baum(V); heil = all(nach.get(p, (0, 0))[:2] == vor[p] for p in vor) and len(nach) == len(vor)
    print("%s   Vorlage unverändert" % ("OK" if heil else "FAIL")); print("%s   %s: %d von %d Läufen ohne Fehler, zusammen %s" % ("OK" if gut == ANZ else "FAIL", ART, gut, ANZ, dict(summen)))
    sys.exit(0 if gut == ANZ and heil else 1)
