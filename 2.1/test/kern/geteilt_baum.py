# PS5 Cleanup 2.1 - Testbaum (Wächter 02.01.2027): zwei Apps, ein Ordner. python3 -I geteilt_baum.py <w> beide|eine|keine
import os, sys
W, V = sys.argv[1], sys.argv[2]
def datei(p, inhalt="x"):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True); open(q, "w").write(inhalt)
def kachel(tid, titel):
    j = f'{{"titleId":"{tid}","applicationCategoryType":0,"localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
    datei(f"/user/appmeta/{tid}/param.json", j); datei(f"/system_data/priv/appmeta/{tid}/param.json", j); datei(f"/user/app/{tid}/app.pkg")
EINE = [("PPSA99581", "PS5LM Plus"), ("PPSA83150", "Majora's Mask 3D Recompiled"), ("PPSA99198", "LONGSHOT PLUS"), ("PPSA74210", "Lmkg TV"), ("PPSA11018", "PC5")]
ZWEITE = [("PPSA99582", "PS5LM Strata"), ("PPSA83151", "Ocarina of Time 3D Recompiled"), ("PPSA99796", "Project Ura"), ("PPSA99995", "Prospero Win")]
if V != "keine": [kachel(*x) for x in EINE]
if V == "beide": [kachel(*x) for x in ZWEITE]
# Code-Prüfung 828 Nr. 4: im Ordner nennt eine Datei nur EINE der beiden Apps - er steht trotzdem für sich, wenn beide da sind
datei("/user/data/PS5LM/PPSA99581.json", "{}"); datei("/user/data/triaevum/PPSA83151.cfg"); datei("/user/data/prospero-win/spiele/spiel.exe")
# Prüfung 829: die eigene Programmdatei im Ordner nennt nur ihn - auch darüber kommt er nicht zu einer der beiden
with open((os.makedirs(W + "/user/data/longshot", exist_ok=True), W + "/user/data/longshot/longshot.elf")[1], "wb") as f: f.write(b"\x7fELF\x02\x01\x01" + bytes(57) + b"/data/longshot/config.json\0/data/longshot/spiele\0Longshot Plus\0" + bytes(600))
datei("/user/data/PS5LM/models/gemma.gguf"); datei("/user/data/PS5LM/benchmarks.json", "{}"); datei("/user/data/ps5-drive/benchmarks.txt")
datei("/user/data/triaevum/mm3d/save.bin"); datei("/user/data/triaevum/oot3d/save.bin"); datei("/user/data/longshot/spiel.nup")
datei("/user/data/ura/player/save.dat"); datei("/user/data/ura-llvm-test.log"); datei("/user/data/lmkg-tv/registro.txt")
