# Claude 06.12.2026 Fundament 1.6: Ausgangswerte (Messlatte) für Stabilität / Genauigkeit / Verlässlichkeit aus allen Protokollen
import re, glob, sys, statistics, collections
sys.stdout.reconfigure(encoding='utf-8')
Z = "F:/AI Neuburg v2.0/Werkzeuge/PS5/1.7/test/rueckmeldungen"
R = collections.defaultdict(lambda: collections.defaultdict(list))
for f in glob.glob(Z + "/*.txt"):
    t = open(f, encoding='utf-8', errors='replace').read()
    m = re.search(r"\| v ([\d.]+) ", t); v = m.group(1) if m else "?"
    v = '.'.join(v.split('.')[:2]) if not v.startswith('1.0') else '1.0.x'
    L = t.splitlines()
    gel = [l for l in L if re.match(r'\s*(gelöscht|deleted|eliminado|excluído|apagado)\s', l)]
    unb = [l for l in gel if re.search(r'Spiel/App unbekannt|game/app unknown|desconocid|desconhecid', l)]
    R[v]['laeufe'].append(1)
    R[v]['geloescht'].append(len(gel)); R[v]['unbekannt'].append(len(unb))
    R[v]['zweifel'].append(len(re.findall(r'nicht fest zu|not fixed to', t)))
    R[v]['fehlerzeilen'].append(len(re.findall(r'^\s*(FEHLER|ERROR)\b', t, re.M)))
    R[v]['stopp'].append(1 if re.search(r'SICHERHEITSSTOPP|SAFETY STOP', t) else 0)
    R[v]['rest'].append(1 if re.search(r'nicht alles gelöscht|not everything was deleted|unvollständig|incomplete', t, re.I) else 0)
    s = re.search(r'(?:Zeit: Nachschauen|Time: scan) (\d+) ms', t)
    if s: R[v]['scan_s'].append(int(s.group(1)) / 1000)
    p = re.search(r'(?:Höchststand|peak) (\d+) MB', t)
    if p: R[v]['peak'].append(int(p.group(1)))
def med(x): return round(statistics.median(x), 1) if x else '-'
print("Version | Läufe | gelöschte Zeilen | davon 'unbekannt' | Zweifel/Lauf | Fehlerzeilen | Stopps | Rest gemeldet | Nachschauen Median/90% (s) | Speicher Median/max MB")
for v in sorted(R):
    d = R[v]; g = sum(d['geloescht']); u = sum(d['unbekannt'])
    sc = sorted(d['scan_s']); p90 = sc[int(len(sc) * 0.9)] if sc else '-'
    print(f"{v} | {len(d['laeufe'])} | {g} | {u} ({100*u/g if g else 0:.0f} %) | {sum(d['zweifel'])/len(d['laeufe']):.2f} | {sum(d['fehlerzeilen'])} | {sum(d['stopp'])} | {sum(d['rest'])} | {med(sc)}/{p90} ({len(sc)} mit Zeit) | {med(d['peak'])}/{max(d['peak']) if d['peak'] else '-'}")
