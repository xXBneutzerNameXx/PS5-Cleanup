# Claude 06.12.2026 Fundament-Prüfung: Funktionen im Kern, die im Programm (kern/app/start, nur .c-Dateien) nirgends benutzt werden
# Zählt alle Vorkommen des Namens als Wort in .c-Dateien, abzüglich der Definition selbst. Kommentare werden entfernt.
import re, glob, os, sys, collections
sys.stdout.reconfigure(encoding='utf-8')
K = "F:/AI Neuburg v2.0/Werkzeuge/PS5/2.0"
def lies(p):
    s = open(p, encoding='utf-8', errors='replace').read()
    s = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), s, flags=re.S)
    return re.sub(r'//[^\n]*', '', s)
wort = re.compile(r'[A-Za-z_]\w*')
def zaehle(dateien):
    c = collections.Counter()
    for p in dateien: c.update(wort.findall(lies(p)))
    return c
prod = zaehle([p for d in ('kern', 'kern/suche', 'app', 'app/teile', 'start') for p in glob.glob(f"{K}/{d}/*.c")])   # 2.0: auch kern/suche
test = zaehle(glob.glob(f"{K}/test/**/*.c", recursive=True))
defrx = re.compile(r'^(?:static\s+)?(?:inline\s+)?(?:const\s+)?[A-Za-z_][\w\s\*]*?\b([A-Za-z_]\w*)\s*\([^;{]*\)\s*\{', re.M)
erg = collections.defaultdict(list)
for p in sorted(glob.glob(f"{K}/kern/*.c") + glob.glob(f"{K}/kern/suche/*.c")):   # 2.0: auch kern/suche
    s = lies(p)
    for m in defrx.finditer(s):
        n = m.group(1)
        if n in ('if', 'for', 'while', 'switch', 'return', 'sizeof'): continue
        if prod[n] - 1 <= 0:
            erg['nur Test' if test[n] else 'nirgends benutzt'].append(f"{os.path.basename(p)}:{s[:m.start()].count(chr(10)) + 1} {n}")
for k, v in erg.items():
    print(f"== {k}: {len(v)}"); print("\n".join(v))
