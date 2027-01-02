#!/bin/bash
# PS5 Cleanup 2.1 - NEU 01.01.2027 (F-111): sehr viele Einträge durch alle Abläufe, harte Obergrenze für den Arbeitsspeicher (test_viele.py). Läuft in WSL.
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1}"
mkdir -p $HOME; ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k; T=$HOME/ps5c-test/viele; B=$HOME/ps5c-bau/viele
E=$KK/test/kern/ergebnis; mkdir -p $B/o "$E"; rm -rf $T; mkdir -p $T
exec > "$E/viele.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
cd $KK/app || { echo "FAIL Ordner app fehlt"; exit 1; }
Q="app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c $(ls $KK/kern/*.c | tr '\n' ' ') $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c"
# wie die Fassung für die PS5 mit Löschen (KERN_LOESCHEN), ohne Papier-Schicht (VORSCHAU_ECHT, nur unter ps5c-test)
F="-O1 -g -w -fno-omit-frame-pointer -DVORSCHAU -DVORSCHAU_ECHT -DKERN_LOESCHEN -DPORT_ERSTER=9360 -DPORT_LETZTER=9369 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson -I$KK/kern"
rm -f $B/o/*.o; printf '%s\n' $Q | xargs -P 8 -I{} bash -c 'gcc -c '"$F"' {} -o '$B'/o/$(basename {} .c)_$(echo {} | md5sum | cut -c1-6).o' || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
gcc $B/o/*.o -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2) -o $B/hg || { echo "FAIL BINDEN FEHLGESCHLAGEN"; exit 1; }
cp -r $KK/test/ref105/root9 $T/w && python3 -I $KK/test/kern/zuordnung_baum.py $T/w > $T/baum.txt 2>&1; mkdir -p $T/w/mnt/usb0
N=${ORDNER:-1500}
python3 -I -c "
import os,sys
w,n=sys.argv[1],int(sys.argv[2])
def d(p,*namen):
    os.makedirs(w+p,exist_ok=True)
    for i,x in enumerate(namen): open(w+p+'/'+x,'wb').write((p+x).encode()*(3+i))
for i in range(n):
    d(f'/user/data/Eigener Ordner mit langem Namen {i:04d}','liesmich.txt'); d(f'/user/data/Eigener Ordner mit langem Namen {i:04d}/daten/tief','a.bin','b.bin','c.bin')
    d(f'/user/home/u1/savedata_prospero/PPSA4{i:04d}','s.dat'); d(f'/user/home/u1/trophy2/nobackup/data/NPWR4{i:04d}_00','TRPTITLE.DAT'); d(f'/user/trophy2/nobackup/conf/NPWR4{i:04d}_00','TROPHY.UCP')
    d(f'/user/av_contents/photo/NPXS40087/PPSA4{i%60:04d}/{i%40:03x}',f'20261201_{i:06d}_{i:08d}.jpg')
" $T/w $N
# 130 MB bei 7.868 Einträgen (gemessen: höchstens 116, zwei Nachschauen direkt hintereinander) - die eigene Bremse des Programms greift bei 150
python3 -I $KK/test/kern/test_viele.py $B/hg $T/w $T $KK/test/kern/test_abbruch_asan.py $N ${GRENZE:-130}; RC=$?
[ "$RC" = 0 ] && rm -rf $T   # viele Tausend kleine Dateien
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
