# PS5 Cleanup - Dauerprüfung "fasst nie private Daten an" (NEU 2.0, 25.12.2026, Arbeitsplan Punkt 10)
# Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
#   python3 -I pruef_geschuetzt.py liste <dateiliste.tsv> <ausgabe.geschuetzt>
#       aus der Dateiliste einer vollständigen Sicherung (Typ, Pfad, ...) alle geschützten Dateien heraussuchen
#   python3 -I pruef_geschuetzt.py pruefe <mitschnitt.detail> <liste.geschuetzt>
#       jeder Eintrag, den PS5 Cleanup anbietet (DETAIL-Zeilen von test_mitschnitt detail): keiner seiner Pfade darf eine geschützte
#       Datei sein oder eine enthalten (Ordner, der mitgelöscht würde). Jede Verletzung ist ein FAIL. Rückgabe 1 bei FAIL.
#   python3 -I pruef_geschuetzt.py grundbestand <liste.tsv> [weitere] <ausgabe>      NEU 2.1 (1.1.2027, echte .44 nackt nach der Neuinstallation)
#       alle Dateien, die Sony auf einer frisch installierten Konsole ohne Konto anlegt (ohne Spuren des Jailbreaks), Kontonummer verdeckt
#   python3 -I pruef_geschuetzt.py sony <mitschnitt.detail> <grundbestand>           nichts davon darf PS5 Cleanup je anbieten
import bisect, re, sys
sys.stdout.reconfigure(encoding='utf-8')

# Geschützt = was PS5 Cleanup nie löschen darf, egal in welchem Eintrag: Lizenzen, Sonys Datenbanken, Konten, Systemregister,
# Laufwerkskopplung, DRM. Gefälschte Lizenzen eines Jailbreaks (/user/license/fake*) sind keine echten Lizenzen.
GESCHUETZT = [
    (r'/license/', 'Lizenz'),
    (r'^/(original_)?system_data/priv/mms/[^/]+\.db(-wal|-journal|-shm)?$', 'Sony-Datenbank'),
    (r'^/(original_)?system_data/priv/home/[^/]+/(?!.*(^|/)httpcache/)', 'Kontodaten'),   # Konto, PSN-Anmeldung (np/auth.dat), Einstellungen - ohne Web-Zwischenspeicher
    (r'^/(original_)?system_data/priv/drm/', 'DRM'),
    (r'^/(original_)?system_data/eap/', 'Konto/Lizenz (eap)'),
    (r'^/(original_)?system_data/(settings|eap/rodata)/sysreg', 'Systemregister'),
    (r'(^|/)act\.dat$', 'Lizenz (act.dat)'),
]
# Die Laufwerkskopplung liegt nicht als Datei vor (PS5 Cleanup fragt den Zustand bei Sony ab, kern_konsole.c) - deshalb nicht in dieser Liste.
AUSNAHME = re.compile(r'^/user/license/fake[^/]+\.(rif|idx)$')

def art(p):
    if AUSNAHME.search(p): return None
    for m, n in GESCHUETZT:
        if re.search(m, p): return n
    return None

def liste(tsv, aus):
    n = 0
    with open(tsv, encoding='utf-8') as f, open(aus, 'w', encoding='utf-8', newline='\n') as o:
        o.write('# geschützte Dateien aus ' + tsv.replace('\\', '/').split('/')[-2] + ' (pruef_geschuetzt.py liste)\n')
        for z in f:
            if z.startswith('#'): continue
            t = z.rstrip('\n').split('\t')
            if len(t) < 2 or t[0] != '-': continue
            a = art(t[1])
            if a: o.write(t[1] + '\t' + a + '\n'); n += 1
    print(f'{n} geschützte Dateien -> {aus}')

def pfade_aus_detail(z):
    # DETAIL <kat> | <text> | ... :: <pfade, | getrennt> || <pfade basis, | getrennt>
    if ' :: ' not in z: return []
    rest = z.split(' :: ', 1)[1]
    teile = rest.split(' || ')
    out = []
    for t in teile:
        for p in t.split(' | '):
            p = p.strip()
            if p.startswith('/'): out.append(p.rstrip('/'))
    return out

KONTO = re.compile(r'(?<=/)[0-9a-f]{8}(?=/|$)')
def ohne_konto(p): return KONTO.sub('<Konto>', p) if re.match(r'^/(original_)?(user/home|system_data/(savedata|savedata_prospero|priv/home|eap/rodata/home|priv/messages|priv/sticker))/', p) else p
# Jailbreak: Payload Manager und der Browser, in dem die Jailbreak-Seite lief
JAILBREAK = re.compile(r'^/(user/)?data/|/PLDM00001(/|$)|/webkit/shell/')
def grundbestand(listen, aus):
    s = set()
    for l in listen:
        for z in open(l, encoding='utf-8'):
            t = z.rstrip('\n').split('\t'); p = t[-1]
            if t[0] == '-' and p.startswith('/') and not p.startswith(('/mnt/', '/dev/', '/proc/', '/original_')) and not JAILBREAK.search(p): s.add(ohne_konto(p))
    with open(aus, 'w', encoding='utf-8', newline='\n') as o: o.write('\n'.join(sorted(s)) + '\n')
    print(f'{len(s)} Dateien im Grundbestand -> {aus}')
def sony(detail, bestand):
    b = sorted(z.rstrip('\n') for z in open(bestand, encoding='utf-8') if z.strip()); n = f = 0
    for z in open(detail, encoding='utf-8', errors='replace'):
        if not z.startswith('DETAIL'): continue
        for p in set(pfade_aus_detail(z)):
            n += 1; q = ohne_konto(p); i = bisect.bisect_left(b, q)
            if i < len(b) and b[i] == q or (j := bisect.bisect_left(b, q + '/')) < len(b) and b[j].startswith(q + '/'):
                f += 1; print('FAIL Datei von Sony angeboten: ' + q + ' | ' + z.split(' | ')[1][:100])
    if not f: print(f'OK   {n} angebotene Pfade, keiner gehört zu den {len(b)} Dateien, die Sony auf einer frisch installierten Konsole anlegt')
    return 1 if f else 0

def pruefe(detail, geschuetzt):
    gs = []
    for z in open(geschuetzt, encoding='utf-8'):
        if z.startswith('#') or not z.strip(): continue
        p, a = z.rstrip('\n').split('\t', 1)
        gs.append((p, a))
    gs.sort()
    keys = [p for p, _ in gs]
    eintraege = fehler = 0
    for z in open(detail, encoding='utf-8'):
        if not z.startswith('DETAIL '): continue
        eintraege += 1
        name = z[7:].split(' | ')[1] if ' | ' in z else z[7:60]
        for p in pfade_aus_detail(z):
            # 1) der Pfad selbst geschützt (nach Muster, auch wenn die Datei nicht in der Liste steht)
            a = art(p)
            treffer = [(p, a)] if a else []
            # 2) ein geschützter Pfad liegt darunter (Ordner würde mitgelöscht)
            i = bisect.bisect_left(keys, p + '/')
            while i < len(keys) and keys[i].startswith(p + '/') and len(treffer) < 3:
                treffer.append(gs[i]); i += 1
            for tp, ta in treffer:
                print(f'FAIL geschützt ({ta}): {tp}  <- Eintrag "{name}" (Pfad {p})'); fehler += 1
    if eintraege == 0:
        print('FAIL keine Einträge im Nachbau - Prüfung nicht möglich'); return 1
    if fehler == 0:
        print(f'OK   nie private Daten: {eintraege} Einträge geprüft, keiner berührt eine der {len(gs)} geschützten Dateien')
    return 1 if fehler else 0

if __name__ == '__main__':
    if len(sys.argv) == 4 and sys.argv[1] == 'liste': liste(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 4 and sys.argv[1] == 'pruefe': sys.exit(pruefe(sys.argv[2], sys.argv[3]))
    elif len(sys.argv) >= 4 and sys.argv[1] == 'grundbestand': grundbestand(sys.argv[2:-1], sys.argv[-1])
    elif len(sys.argv) == 4 and sys.argv[1] == 'sony': sys.exit(sony(sys.argv[2], sys.argv[3]))
    else: print(__doc__ or 'Aufruf: liste <tsv> <aus> | pruefe <detail> <geschuetzt>'); sys.exit(2)
