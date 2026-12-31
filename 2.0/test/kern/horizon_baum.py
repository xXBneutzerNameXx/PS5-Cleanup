# PS5 Cleanup 2.0 - Testbaum Prüfung 792: Ordner /data/horizon (Prospero Horizon) mit weiterem Profil. python3 -I horizon_baum.py <w> mit|ohne|umbenannt
# mit: die App ist da · ohne: die App fehlt, dafür liegt ein Spiel "Horizon ..." auf der Konsole · umbenannt: Kachel mit fremder Nummer - nicht raten
import os, sys
W, V = sys.argv[1], sys.argv[2]
def datei(p, inhalt="x"):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True); open(q, "w").write(inhalt)
def kachel(tid, titel):
    j = f'{{"titleId":"{tid}","applicationCategoryType":0,"localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
    datei(f"/user/appmeta/{tid}/param.json", j); datei(f"/system_data/priv/appmeta/{tid}/param.json", j); datei(f"/user/app/{tid}/app.pkg")
kachel("PPSA01521", "Horizon Forbidden West"); kachel("PPSA99996", "Nuvio Pro"); datei("/user/data/nuvio/config.json", "{}")   # Prüfung 793 P3-1
if V == "mit": kachel("PPSA99364", "Prospero Horizon")
if V == "umbenannt": kachel("PPSA98765", "Prospero Horizon Beta")
datei("/user/data/horizon/title.log"); datei("/user/data/horizon/accounts/a.json", "{}"); datei("/user/data/horizon/saves/Welt1/level.dat")
if V != "umbenannt": datei("/user/data/horizon/splitscreen/profiles/Zwei/saves/Welt2/level.dat")
