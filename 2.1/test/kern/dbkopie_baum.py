# PS5 Cleanup 2.0 - NEU 30.12.2026 (E-3012-03): Testbäume zu ps5-db-restore (github.com/Maleficent-Fee-6131/ps5-db-restore, v0.2.0, main() gelesen).
# Es legt bei jedem Lauf /data/ps5upload/dbcopy/backup-dbr-<Zeit>/app.db und appinfo.db an, dazu dbcopy/dbr_last_run.log und auf Wunsch
# ps5_db_restore_titles.txt - alles im Ordner eines ANDEREN Programms (PS5 Upload).   python3 -I dbkopie_baum.py <w = Kopie von root9> <Variante>
#   kachel   PS5 Upload installiert, mit eigenen Sicherungen      ohne     PS5 Upload deinstalliert, sein Ordner mit Sicherungen blieb
#   nur      PS5 Upload war nie da, Datei des neuen Tools liegt da      leer     wie nur, auch die Datei des Tools ist weg
#   anderes  ein unbekanntes Programm legt dasselbe in seinem Ordner ab (gleiche Regel ohne Namensliste)
#   eigen    PS5 Upload installiert, in seinem Ordner eine Kopie, die NICHT von ps5-db-restore stammt (Prüfung 787 P2)
#   viele    wie anderes, aber 260 Kopien (bis 787 wurde nach 200 Unterordnern still aufgehört)
#   falsch   wie anderes, aber app.db ist keine Datenbank bzw. liegt nur hinter einer Verknüpfung
import os, shutil, sqlite3, sys
W, V = sys.argv[1], sys.argv[2]
def datei(p, inhalt=b"x"):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True); open(q, "wb").write(inhalt if isinstance(inhalt, bytes) else inhalt.encode())
def db(p, tab):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True); c = sqlite3.connect(q); c.execute("create table %s (titleId text)" % tab); c.commit(); c.close()
def prog(*pfade):
    b = b"\x7fELF\x02\x01\x01" + b"\0" * 357
    for p in pfade: b += p.encode() + b"\0" + b"\x90" * 29 + b"\0"
    return b + b"\0" * 300
P = "/user/data/ps5upload"
if V not in ("kachel", "eigen"):
    for q in ("/user/app/PSUP00001", "/user/appmeta/PSUP00001", "/system_data/priv/appmeta/PSUP00001", P): shutil.rmtree(W + q, ignore_errors=True)
if V in ("kachel", "ohne", "eigen"):
    datei(P + "/save-backups/PPSA01234/stand.bin", b"S" * 900); datei(P + "/settings.json", "{}")
if V == "eigen": db(P + "/db-backup/2026-12-01/app.db", "tbl_contentinfo"); sys.exit(0)
if V == "viele":
    P = "/user/data/katzenwerk"; datei(P + "/katze.cfg", "c"); db(P + "/backup/n000/app.db", "tbl_contentinfo"); d = open(W + P + "/backup/n000/app.db", "rb").read()
    for i in range(1, 260): datei(P + "/backup/n%03d/app.db" % i, d)
    sys.exit(0)
if V == "falsch":
    P = "/user/data/katzenwerk"; datei(P + "/katze.cfg", "c"); datei(P + "/dbcopy/backup-dbr-1798578366/app.db", "kein SQLite, nur Text"); datei(P + "/backup-2/app.db", "")
    db("/mnt/usb0/fremd/app.db", "tbl_contentinfo"); os.symlink("/mnt/usb0/fremd", W + P + "/db-link"); sys.exit(0)
if V == "anderes": P = "/user/data/katzenwerk"; datei(P + "/katze.cfg", "c")
for n in ("1798578366", "1798631992"):
    db(P + "/dbcopy/backup-dbr-%s/app.db" % n, "tbl_contentinfo"); db(P + "/dbcopy/backup-dbr-%s/appinfo.db" % n, "tbl_appinfo")
datei(P + "/dbcopy/dbr_last_run.log", "[DBR] done"); 
if V != "anderes": datei(P + "/ps5_db_restore_titles.txt", "PPSA21567\n")
if V in ("kachel", "ohne", "nur"):
    datei("/user/data/pldmgr/payloads/local/ps5_db_restore/ps5_db_restore.elf", prog("/mnt/ext1/user/app", "/user/app", "/user/appmeta", "/system_data/priv/appmeta", "/system_data/priv/mms/app.db",
          "/system_data/priv/mms/appinfo.db", "/data/ps5upload/dbcopy", "/data/ps5upload/ps5_db_restore_titles.txt", "%s/backup-dbr-%lld", "/data/ps5upload/dbcopy/dbr_last_run.log", "/data/homebrew", "/data/etaHEN/games"))
