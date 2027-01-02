/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * zugriff_datei.c - Zugriffsschicht direkt aufs Dateisystem.
 *
 * Verhält sich bei jedem Grundbefehl so wie der FTP-Server, mit dem 1.0.5
 * getestet wurde (miniftp4.py): gleiche Codes, gleiche Texte, gleiche
 * Reihenfolge der Ordnerliste (sortiert), Verknüpfungen werden nie verfolgt.
 *
 * SICHERHEIT: Die verändernden Befehle (STOR, SITE CHMOD, DELE, RMD, RMDA)
 * sind nur eingebaut, wenn mit -DKERN_LOESCHEN gebaut wird. Das PS5-Programm
 * wird bis zur ausdrücklichen Freigabe OHNE diesen Schalter gebaut - dann
 * antwortet jeder dieser Befehle mit "550 nicht eingebaut" und nichts passiert.
 *
 * NEU 1.0.9 (da_Chris86 08.11.2026): private Ordner von Programmen (Playden & Co.) - siehe "Besitzer-Wechsel".
 */
#define _GNU_SOURCE
#include "zugriff.h"
#include "cJSON.h"
#include <dirent.h>
#include <strings.h>   /* NEU 1.9: strncasecmp */
#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef KERN_LOESCHEN
#ifdef __linux__
#include <sys/sysmacros.h>
#include <sys/statvfs.h>
#else
#include <sys/param.h>
#include <sys/mount.h>
#endif
#endif
/* NEU 18.11.2026: Ordner, die über ihren Pfad geöffnet werden, merken - für den zweiten Weg auf FW 13.x (kern/ps5_pfadweg.c, nur PS5-Bau
 * und PC-Nachbildung). Ohne bau/ps5_systemaufrufe.h (PC-Tests) wirkungslos. */
#ifndef PS5C_PFADWEG
#define ps5c_ordner_merken(fd, pfad) ((void)0)
#endif

typedef struct pv_ort { char art; unsigned uid; int n; const char *pfad; } pv_ort;   /* NEU 1.0.9: ein privater Ort (L gelesen, W gelöscht) */
typedef struct {
    datei_optionen o;
    bool tot;                    /* DIEON: Verbindung "abgerissen" */
    pthread_t sm; bool sm_laeuft; volatile bool sm_ende;
    pthread_mutex_t pv_m;        /* NEU 1.0.9: private Orte (Besitzer-Wechsel) - alles darunter nur mit pv_m */
    arena *pv_a; pv_ort *pv; int pv_n, pv_cap, pv_mehr;
} dz;


static antwort A(arena *a, int code, const char *text) { antwort r = { code, a_kopie(a, text), 0 }; return r; }
static antwort AA(arena *a, int code, const char *text, unsigned art) { antwort r = A(a, code, text); r.art = art; return r; }   /* NEU 1.1 (zugriff.h ANTW_...) */

/* posixpath.normpath + "führendes // -> /" wie real() in miniftp4.py */
static const char *norm(arena *a, const char *p)
{
    size_t n = strlen(p);
    /* F-111: ist der Pfad schon glatt (fast immer), bleibt er, wie er ist - vorher je Frage rund 9 Byte je Zeichen Zwischenspeicher */
    if (p[0] == '/' && p[1] && p[n - 1] != '/') {
        const char *s = p; while (*s && !(s[0] == '/' && (s[1] == '/' || (s[1] == '.' && (!s[2] || s[2] == '/' || (s[2] == '.' && (!s[3] || s[3] == '/'))))))) s++;
        if (!*s) return p;
    }
    const char **teil = a_hole(a, sizeof(char *) * (n + 1));
    int k = 0;
    char *kopie = a_kopie(a, p);
    char *sp = NULL;
    for (char *s = strtok_r(kopie, "/", &sp); s; s = strtok_r(NULL, "/", &sp)) {
        if (strcmp(s, ".") == 0) continue;
        if (strcmp(s, "..") == 0) { if (k) k--; continue; }
        teil[k++] = s;
    }
    if (!k) return "/";
    size_t l = 1; for (int i = 0; i < k; i++) l += strlen(teil[i]) + 1;
    char *d = a_hole(a, l + 1), *o = d;
    for (int i = 0; i < k; i++) { *o++ = '/'; size_t x = strlen(teil[i]); memcpy(o, teil[i], x); o += x; }
    *o = 0;
    return d;
}
static const char *echt(dz *d, arena *a, const char *v) { return d->o.wurzel && d->o.wurzel[0] ? VERB(a, d->o.wurzel, v) : v; }   /* F-111: auf der PS5 ohne Kopie */

static const char *env(dz *d, const char *name) { if (!d->o.test_einspielungen) return NULL; const char *e = getenv(name); return (e && *e) ? e : NULL; }

/* DIEON: enthält die Befehlszeile den Text, reißt die "Verbindung" ab */
static bool stirbt(dz *d, const char *zeile)
{
    if (d->tot) return true;
    const char *x = env(d, "DIEON");
    if (x && strstr(zeile, x)) d->tot = true;
    return d->tot;
}
/* F-111: die Befehlszeile nur zusammensetzen, wenn die Test-Einspielung an ist (jede Frage legte sonst eine Kopie des Pfads ab) */
#define STIRBT(d, zeile) ((d)->tot || ((d)->o.test_einspielungen && stirbt(d, zeile)))
static const antwort TOT = { -1, "" };

static bool liste_hat(const char *liste, const char *v)   /* "a,b,c" */
{
    if (!liste) return false;
    char buf[4096]; snprintf(buf, sizeof buf, "%s", liste);
    char *sp = NULL;
    for (char *s = strtok_r(buf, ",", &sp); s; s = strtok_r(NULL, ",", &sp)) if (*s && strcmp(s, v) == 0) return true;
    return false;
}
static bool fake(dz *d, const char *v)                     /* FAKELINKS: Ordner, die als Verknüpfung gemeldet werden */
{
    const char *f = env(d, "FAKELINKS");
    if (!f) return false;
    char buf[4096]; snprintf(buf, sizeof buf, "%s", f);
    char *sp = NULL;
    for (char *s = strtok_r(buf, ",", &sp); s; s = strtok_r(NULL, ",", &sp)) {
        while (*s == '/') s++;
        size_t l = strlen(s); while (l && s[l - 1] == '/') s[--l] = 0;
        if (l && strcmp(v + 1, s) == 0) return true;
    }
    return false;
}

static bool ist_datei(const char *r) { struct stat st; return stat(r, &st) == 0 && S_ISREG(st.st_mode); }
#ifdef KERN_LOESCHEN
static bool da(const char *r) { struct stat st; return stat(r, &st) == 0; }
#endif

/* NEU 1.0.7 (Prüf-ELF auf der PS5, 31.10.2026 23:06): access() prüft mit der "echten" Benutzerkennung des Prozesses. Ein Payload
 * ohne angehobene Rechte (Prüf-ELF) bekam so "550" für /user/appmeta, obwohl er den Ordner tatsächlich öffnen kann. Darum zusätzlich
 * wirklich öffnen (nur lesen) - verhält sich in der App (Rechte angehoben, access() klappt schon) genau wie bisher. (1.0.9: ordner_pruefen) */

/* ---------------------------------------------------------------- Besitzer-Wechsel (NEU 1.0.9)
 * da_Chris86 08.11.2026 08:02: Programme wie Playden schreiben Daten, die man danach nicht mehr loswird - "Man müsste halt nur rausfinden,
 * wie diese Programme ihre Ordner anlegen". Playden (leolobato/playden-ps5): runtime-state, user/game-settings-private, art und games/<Kennung>
 * mit Rechten 0700 (Dateien 0600) - "Root can't bypass permissions on the console". Auf da_Chris86s PS5 gehörten sie Benutzer 1. Bis 1.0.8
 * galten solche Ordner als nicht lesbar: geschützt, still übersprungen, nach dem Löschen blieb der Ordner des Programms stehen.
 * 08:20 ("du kennst den Programmcode besser ... der User muss auch sehen, was passiert"), entschieden:
 *  - Scheitert ein Schritt an fehlenden Rechten (EACCES/EPERM), wird er EINMAL als Besitzer dessen wiederholt, was den Weg versperrt -
 *    so wie Playden selbst (seteuid). Gewechselt wird nur auf den eingetragenen Besitzer (lstat/fstat), nie auf root.
 *  - nur unter /user/data (= /data) und auf M.2 / erweitertem Speicher außer <Laufwerk>/user, system_data, lost+found (besitzer_erlaubt);
 *    Sony-Bereiche nie. Verknüpfungen werden nie verfolgt (jeder Teil des Weges ohne Verknüpfung geöffnet).
 *  - lesen: "ist der Ordner da" (CWD), Ordnerliste, Datei öffnen. Löschen: nur in DELE, RMD und RMDA - nie Rechte ändern, nie schreiben.
 *  - was auch als Besitzer nicht geht, bleibt wie bisher: nicht lesbar = geschützt, nie gelöscht.
 *  - klappt das Zurückwechseln nicht (zugriff_rechte_kaputt), verändert diese Schicht nichts mehr (der Kern hört auf).
 *  - jeder Ort, an dem gewechselt wurde, wird gemerkt ("SITE PRIVAT-LISTE?") - Liste, Erklärung und Protokoll zeigen ihn.
 * Der Wechsel gilt auf der PS5 für den ganzen Prozess (alle Fäden). Darum hält jede Frage an diese Schicht die Lesesperre und der Wechsel
 * die Schreibsperre: solange gewechselt ist, wartet jede andere Datei-Arbeit. Die Oberfläche nimmt dieselbe Sperre für ihre Bilder. */
bool (*zugriff_als_besitzer)(int dfd, const char *name, unsigned uid, bool (*tu)(void *c), void *c) = NULL;
volatile bool zugriff_rechte_kaputt = false;
volatile bool zugriff_sony_ordner_gewaehlt = false;   /* NEU 2.1 (F-108) */
static pthread_rwlock_t g_wechsel = PTHREAD_RWLOCK_INITIALIZER;
static _Thread_local int g_lesen = 0;                 /* Lesesperre dieses Fadens - gezählt, verschachtelt erlaubt */
void zugriff_wechsel_sperren(void) { if (g_lesen++ == 0) pthread_rwlock_rdlock(&g_wechsel); }
bool zugriff_wechsel_versuchen(void)
{
    if (g_lesen > 0) { g_lesen++; return true; }
    if (pthread_rwlock_tryrdlock(&g_wechsel) != 0) return false;
    g_lesen = 1;
    return true;
}
void zugriff_wechsel_frei(void) { if (g_lesen > 0 && --g_lesen == 0) pthread_rwlock_unlock(&g_wechsel); }
/* tu(c) als Besitzer: die eigene Lesesperre kurz abgeben, mit der Schreibsperre allein wechseln, danach wie vorher */
static bool wechseln(int dfd, const char *name, unsigned uid, bool (*tu)(void *c), void *c)
{
    if (!zugriff_als_besitzer || zugriff_rechte_kaputt) return false;
    int t = g_lesen;
    if (t) { g_lesen = 0; pthread_rwlock_unlock(&g_wechsel); }
    pthread_rwlock_wrlock(&g_wechsel);
    bool ok = !zugriff_rechte_kaputt && zugriff_als_besitzer(dfd, name, uid, tu, c);
    int e = errno;
    pthread_rwlock_unlock(&g_wechsel);
    if (t) { pthread_rwlock_rdlock(&g_wechsel); g_lesen = t; }
    errno = e;
    return ok;
}
static bool rechte_fehler(int e) { return e == EACCES || e == EPERM; }
static bool teil_ci(const char *s, size_t l, const char *w)
{
    if (strlen(w) != l) return false;
    for (size_t i = 0; i < l; i++) { char c = s[i]; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if (c != w[i]) return false; }
    return true;
}
/* Darf hier als Besitzer gelesen bzw. gelöscht werden? v: Pfad wie in den Befehlen (norm), mindestens eine Ebene unter /user/data bzw.
 * unter /mnt/ext0 oder /mnt/ext1 - dort nicht in user, system_data, lost+found (wie der Selbstschutz: Systemordner der Laufwerke).
 * NEU 1.0.10: und nur im Ordner eines bekannten Programms (zugriff_besitzer_bekannt) - seit 1.5.1 (#843) nur noch im Sammelordner homebrew,
 * sonst jeder Programmordner; seit 1.7 (#1189) überall jeder Programmordner. *plen = Länge des Programmordners in v (für die
 * Prüfung ohne Verknüpfungen, siehe weg_ansehen). */
bool (*zugriff_besitzer_bekannt)(const char *name) = NULL;
/* 1.4 (#211) bis 1.6: im Sammelordner homebrew durfte der Besitzer-Weg nur in den Ordner eines bekannten Programms oder einer App mit
 * passender sce_sys/param.json (homebrew_app_ordner). NEU 1.7 (#1189, PS5-Test 08.12.2026 mit Testordner PPSA99777 auf der M.2): fehlt
 * die param.json (Sony hat die App schon deinstalliert, oder der Ordner war nie eine App), blieb der private Ordner darin unlesbar - auf
 * M.2/USB ein Sicherheitsstopp, der Rest ließ sich nie mehr löschen. Seit 1.7 gilt dort dieselbe Regel wie seit #843 für jeden
 * Programmordner: der Ordner darin darf als sein Besitzer gelesen und - wenn gewählt - gelöscht werden. Die Einschränkung stammte aus
 * Codex-Prüfung 126 (1.0.10), nicht von da_Chris86. Die Schutzprüfung (G1, Sony-Kopien) läuft wie bisher über den ganzen Ordner. */
static bool besitzer_ort(const char *v, size_t *plen)
{
    if (!v || !zugriff_besitzer_bekannt) return false;
    const char *r;
    if (!strncmp(v, "/user/data/", 11)) r = v + 11;
    else if (!strncmp(v, "/mnt/ext0/", 10) || !strncmp(v, "/mnt/ext1/", 10)) r = v + 10;
    else return false;
    const char *e = strchr(r, '/');
    size_t l = e ? (size_t)(e - r) : strlen(r);
    if (l == 0 || l > 200) return false;
    if (r == v + 10 && (teil_ci(r, l, "user") || teil_ci(r, l, "system_data") || teil_ci(r, l, "lost+found"))) return false;
    if (teil_ci(r, l, "homebrew")) {                     /* Sammelordner: es zählt der Ordner darin */
        if (!e) return false;
        r = e + 1; e = strchr(r, '/'); l = e ? (size_t)(e - r) : strlen(r);
        if (l == 0 || l > 200) return false;
    }
    if (teil_ci(r, l, "homebrew") || teil_ci(r, l, "user")) return false;
    /* NEU 1.5.1 (Rückmeldung #843, isShelf: /data/console-shelf gehört dem App-Benutzer, Rechte 0700 - stand nicht auf der Liste, darum
     * versuchte PS5 Cleanup es nur als root und blieb stehen): jeder Programmordner direkt in /user/data bzw. auf der Erweiterung darf als
     * sein Besitzer gelesen und - wenn der Nutzer ihn gewählt hat - gelöscht werden, ohne Namensliste. Alle übrigen Regeln des Wechsels
     * bleiben (nie über eine Verknüpfung, Gegenprobe Gerät/Knoten, Schutzprüfung vorher, Sony-Bereiche user/system_data ausgeschlossen).
     * NEU 1.7 (#1189): auch im Sammelordner homebrew (vorher nur bekanntes Programm oder Homebrew-App mit param.json, #211). */
    if (plen) *plen = (size_t)(r - v) + l;
    return true;
}
static bool besitzer_erlaubt(const char *v) { return besitzer_ort(v, NULL); }
/* NEU 1.0.10 (Codex-Prüfung 126, P1): als Besitzer nie über eine Verknüpfung. Vom Ordner des Programms an bis v jeden Teil mit lstat
 * ansehen (als Besitzer, darum innerhalb des Wechsels): keine Verknüpfung, unterwegs nur Ordner. Vor und nach dem Schritt - beide Male
 * dieselben Teile (Gerät, Knoten), sonst wurde inzwischen etwas getauscht und das Ergebnis gilt nicht. Ohne openat (Fassungen ohne
 * Löschen, Schreibsperre): nur lstat auf Pfade; die Gegenprobe danach schließt den Tausch zwischen den beiden Blicken aus. */
#define WEG_MAX 48
typedef struct { int n; dev_t dev[WEG_MAX]; ino_t ino[WEG_MAX]; mode_t art; } weg_kette;
static _Thread_local bool g_link_am_ende = false;   /* NEU 13.11.2026 (Codex-Prüfung 180 (4)): nur für DELE einer Verknüpfung selbst */
/* NEU 1.0.10 (Codex-Prüfung 192 (2)): der Besitzer des Ziels, wie es vorher gesehen wurde (privat_weg_x mit soll) - lässt sich das Ziel
 * selbst als root gerade nicht ansehen (PS5: ohne Grund, EBADF), nimmt blockade_finden diesen Besitzer; ob es wirklich dasselbe Ziel ist,
 * prüft der Durchgang als Besitzer mit soll. -1 = keiner. */
static _Thread_local long g_soll_uid = -1;
/* Codex-Prüfung 194: der letzte privat_weg_x (art 1) hat als Besitzer das Ziel mit soll bestätigt, nur das Entfernen scheiterte */
static _Thread_local bool g_art1_geprueft = false;
static bool weg_ansehen(dz *d, arena *a, const char *v, weg_kette *k)
{
    k->n = 0; k->art = 0;
    size_t p;
    if (!besitzer_ort(v, &p)) { errno = EPERM; return false; }
    for (;;) {
        const char *teil = a_kopie(a, v); ((char *)teil)[p] = 0;
        struct stat st;
        if (k->n >= WEG_MAX) { errno = ENAMETOOLONG; return false; }
        if (lstat(echt(d, a, teil), &st) != 0) return false;
        if (S_ISLNK(st.st_mode) && !(v[p] == 0 && g_link_am_ende)) { errno = ELOOP; return false; }
        k->dev[k->n] = st.st_dev; k->ino[k->n] = st.st_ino; k->n++; k->art = st.st_mode;
        if (v[p] == 0) return true;
        if (!S_ISDIR(st.st_mode)) { errno = ENOTDIR; return false; }
        const char *e = strchr(v + p + 1, '/');
        p = e ? (size_t)(e - v) : strlen(v);
    }
}
static bool weg_gleich(const weg_kette *x, const weg_kette *y)
{
    if (x->n != y->n) return false;
    for (int i = 0; i < x->n; i++) if (x->dev[i] != y->dev[i] || x->ino[i] != y->ino[i]) return false;
    return true;
}
/* tu als Besitzer, eingerahmt von weg_ansehen (siehe oben). *kette = Blick davor (für den Vergleich mit einer geöffneten Datei) */
typedef struct { dz *d; arena *a; const char *v; bool (*tu)(void *c); void *c; weg_kette vor; } weg_auftrag;
static bool weg_tu(void *c)
{
    weg_auftrag *w = c;
    if (!weg_ansehen(w->d, w->a, w->v, &w->vor)) return false;
    bool ok = w->tu(w->c);
    int e = errno;
    weg_kette nach;
    if (!weg_ansehen(w->d, w->a, w->v, &nach) || !weg_gleich(&w->vor, &nach)) { errno = EAGAIN; return false; }   /* (ein offenes fd schließt der Aufrufer) */
    errno = e;
    return ok;
}
static bool liegt_in(const char *p, const char *q) { size_t l = strlen(q); return !strncmp(p, q, l) && (p[l] == 0 || p[l] == '/'); }
#define PV_MAX 20000
/* einen Ort merken: L (gelesen) - liegt er in einem schon gemerkten Ort desselben Besitzers, zählt er dort mit; W (gelöscht) je Ziel */
static void privat_merken(dz *d, char art, unsigned uid, const char *pfad, int n)
{
    if (!pfad || strchr(pfad, '\n')) return;
    pthread_mutex_lock(&d->pv_m);
    for (int i = 0; i < d->pv_n; i++) {
        pv_ort *o = &d->pv[i];
        if (o->art != art || o->uid != uid) continue;
        if (art == 'L' ? liegt_in(pfad, o->pfad) : !strcmp(pfad, o->pfad)) { o->n += n; pthread_mutex_unlock(&d->pv_m); return; }
    }
    if (d->pv_n >= PV_MAX) { d->pv_mehr++; pthread_mutex_unlock(&d->pv_m); return; }
    if (d->pv_n == d->pv_cap) {
        int nc = d->pv_cap ? d->pv_cap * 2 : 16;
        pv_ort *x = realloc(d->pv, sizeof *x * (size_t)nc);
        if (!x) { d->pv_mehr++; pthread_mutex_unlock(&d->pv_m); return; }
        d->pv = x; d->pv_cap = nc;
    }
    d->pv[d->pv_n].art = art; d->pv[d->pv_n].uid = uid; d->pv[d->pv_n].n = n; d->pv[d->pv_n].pfad = a_kopie(d->pv_a, pfad);
    d->pv_n++;
    pthread_mutex_unlock(&d->pv_m);
}
/* Was versperrt den Weg zu v? Von der Wurzel Ordner für Ordner (ohne Verknüpfung) bis zum ersten Teil, den diese Rechte nicht öffnen,
 * oder bis v selbst. Liefert den offenen Ordner darüber (*pfd), den Namen darin, den eingetragenen Besitzer und den Pfad des Teils.
 * false = nicht feststellbar (fehlt, Verknüpfung, anderer Fehler) - dann wird nicht gewechselt.
 * Nur open() (lesend) und fstatat: die Fassungen ohne Löschen enthalten kein openat (Schreibsperre, test/kern/lauf_ps4.sh). Jeder Ordner
 * wird ohne Verknüpfung geöffnet und muss derselbe sein, der eben angesehen wurde (sonst wurde er inzwischen getauscht - kein Wechsel). */
static bool blockade_finden(dz *d, arena *a, const char *v, int *pfd, const char **name, unsigned *uid, const char **ort)
{
    const char *w = d->o.wurzel[0] ? d->o.wurzel : "/";
    int fd = open(w, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return false;
    ps5c_ordner_merken(fd, w);
    int vfd = -1; const char *vname = NULL, *vweg = NULL;      /* der Ordner über fd und der Name von fd darin */
    char *kopie = a_kopie(a, v), *sp = NULL;
    const char *weg = "";
    for (char *teil = strtok_r(kopie, "/", &sp); teil; ) {
        char *naechster = strtok_r(NULL, "/", &sp);
        const char *hier = VERB(a, weg, "/", teil);
        struct stat st;
        const char *tb = (!naechster && g_soll_uid > 0) ? env(d, "BLOCK_OHNE_GRUND") : NULL;   /* Test: wie auf der PS5 (nur Testfassung) */
        if ((tb && !strcmp(tb, teil)) ? (errno = 0, 1) : fstatat(fd, teil, &st, AT_SYMLINK_NOFOLLOW) != 0) {
            int fe = errno;
            if (!naechster && g_soll_uid > 0 && (fe == 0 || fe == EBADF)) {   /* Codex-Prüfung 192 (2): das Ziel selbst, ohne Grund nicht ansehbar */
                if (vfd >= 0) close(vfd);
                *pfd = fd; *name = a_kopie(a, teil); *uid = (unsigned)g_soll_uid; *ort = hier; return true;
            }
            errno = fe;
            /* fd ließ sich öffnen, aber nicht durchsuchen: dann versperrt fd selbst */
            struct stat sf;
            if (rechte_fehler(errno) && vfd >= 0 && fstat(fd, &sf) == 0) { close(fd); *pfd = vfd; *name = vname; *uid = (unsigned)sf.st_uid; *ort = vweg; return true; }
            break;
        }
        if (S_ISLNK(st.st_mode)) {                              /* nie über eine Verknüpfung */
            if (!naechster && g_link_am_ende) { if (vfd >= 0) close(vfd); *pfd = fd; *name = a_kopie(a, teil); *uid = (unsigned)st.st_uid; *ort = hier; return true; }   /* nur DELE: die Verknüpfung selbst (Codex-Prüfung 180 (4)) */
            break;
        }
        if (!naechster) { if (vfd >= 0) close(vfd); *pfd = fd; *name = a_kopie(a, teil); *uid = (unsigned)st.st_uid; *ort = hier; return true; }
        const char *nweg = echt(d, a, hier);
        int nfd = open(nweg, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (nfd >= 0) ps5c_ordner_merken(nfd, nweg);
        if (nfd < 0) {
            if (!rechte_fehler(errno)) break;
            if (vfd >= 0) close(vfd);
            *pfd = fd; *name = a_kopie(a, teil); *uid = (unsigned)st.st_uid; *ort = hier; return true;
        }
        struct stat sn;
        if (fstat(nfd, &sn) != 0 || sn.st_ino != st.st_ino || sn.st_dev != st.st_dev) { close(nfd); break; }   /* inzwischen getauscht */
        if (vfd >= 0) close(vfd);
        vfd = fd; vname = a_kopie(a, teil); vweg = hier;
        fd = nfd; weg = hier; teil = naechster;
    }
    close(fd); if (vfd >= 0) close(vfd);
    return false;
}
/* Ein Lese-Schritt (tu) ist an fehlenden Rechten gescheitert: einmal als Besitzer dessen wiederholen, was den Weg zu v versperrt.
 * NEU 1.0.10: eingerahmt von weg_ansehen (nie über eine Verknüpfung); *kette (darf NULL sein) = der Weg zu v, wie er davor aussah */
static bool als_besitzer_nochmal(dz *d, arena *a, const char *v, bool (*tu)(void *c), void *c, weg_kette *kette)
{
    if (!zugriff_als_besitzer || zugriff_rechte_kaputt || !besitzer_erlaubt(v)) return false;
    int pfd; const char *name, *ort; unsigned uid;
    if (!blockade_finden(d, a, v, &pfd, &name, &uid, &ort)) return false;
    weg_auftrag w = { d, a, v, tu, c, { 0 } };
    bool ok = besitzer_erlaubt(ort) && wechseln(pfd, name, uid, weg_tu, &w);
    int e = errno; close(pfd); errno = e;
    if (ok) privat_merken(d, 'L', uid, ort, 1);
    if (kette) *kette = w.vor;
    return ok;
}
/* Datei lesend öffnen, nachdem der normale Weg an fehlenden Rechten scheiterte: als Besitzer, nur gewöhnliche Dateien, nie über eine
 * Verknüpfung (1.0.10: O_NOFOLLOW und die geöffnete Datei muss die sein, die weg_ansehen sah) */
typedef struct { const char *r; int flags; int fd; } oeffnen_auftrag;
static bool oeffnen_tu(void *c) { oeffnen_auftrag *x = c; x->fd = open(x->r, x->flags | O_NOFOLLOW); return x->fd >= 0; }
static int als_besitzer_oeffnen(dz *d, arena *a, const char *v, const char *r, int flags)
{
    oeffnen_auftrag x = { r, flags, -1 };
    weg_kette k;
    bool ok = als_besitzer_nochmal(d, a, v, oeffnen_tu, &x, &k);
    if (!ok) { if (x.fd >= 0) { int e = errno; close(x.fd); errno = e; } return -1; }
    struct stat st;
    if (fstat(x.fd, &st) != 0 || !S_ISREG(st.st_mode) || k.n < 1 || st.st_dev != k.dev[k.n - 1] || st.st_ino != k.ino[k.n - 1]) { close(x.fd); errno = EINVAL; return -1; }
    return x.fd;
}
/* open() wie bisher; scheitert es an fehlenden Rechten, einmal als Besitzer */
_Thread_local bool zugriff_kein_wechsel = false;   /* NEU 2.0 (28.12.2026) */
static int datei_oeffnen(dz *d, arena *a, const char *v, const char *r, int flags)
{
    int fd = open(r, flags);
    if (fd >= 0 || !rechte_fehler(errno) || zugriff_kein_wechsel) return fd;
    int e = errno;
    fd = als_besitzer_oeffnen(d, a, v, r, flags);
    if (fd < 0) errno = e;
    return fd;
}
/* NEU 1.9 (Härtetest 19.12.2026): für zugriff_sicherung_als_besitzer - nur lesend, nur gewöhnliche Dateien (als_besitzer_oeffnen) */
static _Thread_local dz *g_sich_dz = NULL;
static int sich_als_besitzer(arena *a, const char *v, const char *r) { return g_sich_dz ? als_besitzer_oeffnen(g_sich_dz, a, v, r, O_RDONLY | O_NONBLOCK | O_CLOEXEC) : -1; }
/* NEU 1.9 (Härtetest .102 19.12.2026): Angaben als Besitzer (lstat folgt keiner Verknüpfung; Weg über als_besitzer_nochmal wie beim Lesen) */
typedef struct { const char *r; struct stat st; int e; } sich_stat_auftrag;
static bool sich_stat_tu(void *c) { sich_stat_auftrag *x = c; if (lstat(x->r, &x->st) == 0) return true; x->e = errno; return false; }
static int sich_stat_als_besitzer(arena *a, const char *v, const char *r, struct stat *st)
{
    if (!g_sich_dz) return -1;
    sich_stat_auftrag x = { r, { 0 }, 0 };
    if (!als_besitzer_nochmal(g_sich_dz, a, v, sich_stat_tu, &x, NULL)) return x.e == ENOENT || x.e == ENOTDIR ? -2 : -1;   /* Prüfung 705 P3-1 */
    *st = x.st; return 0;
}
/* fopen(r, "rb") wie bisher (nur gewöhnliche Dateien); bei fehlenden Rechten einmal als Besitzer. NULL = *nein gesetzt */
static FILE *lesend_auf(dz *d, arena *a, const char *v, const char *r, antwort *nein)
{
    errno = 0;
    if (ist_datei(r)) {
        FILE *f = fopen(r, "rb");
        if (f) return f;
        if (!rechte_fehler(errno)) { *nein = A(a, 550, VERB(a, "550 ", strerror(errno))); return NULL; }
    } else if (!rechte_fehler(errno)) { *nein = A(a, 550, "550 no"); return NULL; }
    int fd = als_besitzer_oeffnen(d, a, v, r, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    FILE *f = fd >= 0 ? fdopen(fd, "rb") : NULL;
    if (!f) { if (fd >= 0) close(fd); *nein = A(a, 550, "550 no"); }
    return f;
}
/* "SITE PRIVAT?", "SITE PRIVAT-LISTE?", "SITE PRIVAT-NEU" (zugriff.h) */
static antwort d_privat(dz *d, arena *a, const char *befehl)
{
    if (!strcmp(befehl, BEF_PRIVAT_FRAGE)) return zugriff_als_besitzer && !zugriff_rechte_kaputt ? A(a, 200, "200 OK") : A(a, 502, "502 no");
    if (!strcmp(befehl, BEF_PRIVAT_NEU)) {
        pthread_mutex_lock(&d->pv_m);
        arena_frei(d->pv_a); d->pv_a = arena_neu(); d->pv_n = 0; d->pv_mehr = 0;
        pthread_mutex_unlock(&d->pv_m);
        return A(a, 200, "200 OK");
    }
    if (!strcmp(befehl, BEF_PRIVAT_LISTE_FRAGE)) {
        pthread_mutex_lock(&d->pv_m);
        size_t cap = 256, n = 0;
        char *b = malloc(cap);
        if (!b) { pthread_mutex_unlock(&d->pv_m); return A(a, 451, "451 kein Speicher"); }
        n = (size_t)snprintf(b, cap, "200 %d %d\n", d->pv_n, d->pv_mehr);
        for (int i = 0; i < d->pv_n; i++) {
            size_t brauche = strlen(d->pv[i].pfad) + 48;
            if (n + brauche > cap) {
                while (n + brauche > cap) cap *= 2;
                char *x = realloc(b, cap);
                if (!x) { free(b); pthread_mutex_unlock(&d->pv_m); return A(a, 451, "451 kein Speicher"); }
                b = x;
            }
            n += (size_t)snprintf(b + n, cap - n, "%c %u %d %s\n", d->pv[i].art, d->pv[i].uid, d->pv[i].n, d->pv[i].pfad);
        }
        pthread_mutex_unlock(&d->pv_m);
        antwort r = A(a, 200, b);
        free(b);
        return r;
    }
    return A(a, 502, "502 no");
}

/* ---------------------------------------------------------------- lesen */
/* 0 = Ordner ist da und lesbar, sonst errno (wie bisher: stat, dann access, dann wirklich öffnen) */
static int ordner_pruefen_1(const char *r);
/* NEU 1.6 (#899, Gesamttest unter Last: "550" ohne Grund): ein VORÜBERGEHENDER Fehler (unterbrochen, zu viele offene Dateien, Speicher,
 * belegt) ist kein "verweigert" - bis zu dreimal kurz warten und nochmal. Rechte- und "gibt es nicht"-Fehler bleiben sofort. */
static bool voruebergehend(int e) { return e == EINTR || e == EAGAIN || e == EMFILE || e == ENFILE || e == ENOMEM || e == EBUSY; }
static int ordner_pruefen(const char *r)
{
    int f = ordner_pruefen_1(r);
    for (int n = 0; f && voruebergehend(f) && n < 3; n++) { usleep(50000); f = ordner_pruefen_1(r); }
    return f;
}
static int ordner_pruefen_1(const char *r)
{
    struct stat st;
    errno = 0;
    if (stat(r, &st) != 0) return errno ? errno : EIO;
    if (!S_ISDIR(st.st_mode)) return ENOTDIR;
    if (access(r, R_OK | X_OK) == 0) return 0;
    DIR *o = opendir(r);
    if (!o) return errno ? errno : EACCES;
    closedir(o);
    return 0;
}
typedef struct { const char *r; } cwd_auftrag;
static bool cwd_tu(void *c) { return ordner_pruefen(((cwd_auftrag *)c)->r) == 0; }
static antwort d_cwd(zugriff *z, arena *a, const char *pfad)
{
    dz *d = z->zustand;
    if (STIRBT(d, VERB(a, "CWD ", pfad))) return TOT;
    const char *v = norm(a, pfad);
    if (liste_hat(env(d, "DENY"), v)) return A(a, 550, "550 Permission denied");
    const char *r = echt(d, a, v);
    int f = ordner_pruefen(r);
    if (f == 0) return A(a, 250, "250 OK");
    if (rechte_fehler(f)) { cwd_auftrag x = { r }; if (als_besitzer_nochmal(d, a, v, cwd_tu, &x, NULL)) return A(a, 250, "250 OK"); }   /* NEU 1.0.9 */
    /* NEU 1.6 (#899): außer bei "keine Rechte"/"gibt es nicht" den echten Grund mitgeben - im Protokoll stand nur "550 no" */
    if (!rechte_fehler(f) && f != ENOENT && f != ENOTDIR) return A(a, 550, VERB(a, "550 ", strerror(f)));
    /* NEU 1.9 (Prüfung 732 C1.1): "keine Rechte" (auch nach dem Versuch als Besitzer) nicht mehr wie "gibt es nicht" - sonst steht ein auf
     * einer anderen Firmware plötzlich gesperrter Ordner nirgends im Protokoll. Der Code bleibt 550 (Verhalten unverändert). */
    if (rechte_fehler(f)) return A(a, 550, VERB(a, "550 Permission denied (", strerror(f), ")"));
    return A(a, 550, "550 no");
}

static int vergleiche(const void *x, const void *y) { return strcmp(*(const char *const *)x, *(const char *const *)y); }

static antwort liste_lesen(dz *d, arena *a, const char *v, const char *r, kdliste *aus, int *fehler);
typedef struct { dz *d; arena *a; const char *v, *r; kdliste *aus; antwort erg; int fehler; } liste_auftrag;
static bool liste_tu(void *c) { liste_auftrag *x = c; x->erg = liste_lesen(x->d, x->a, x->v, x->r, x->aus, &x->fehler); return x->erg.code < 400; }
#ifdef KERN_LOESCHEN
static bool test_unlesbar(dz *d, const struct stat *st);
#endif
static antwort d_liste(zugriff *z, arena *a, const char *pfad, kdliste *aus)
{
    dz *d = z->zustand;
    aus->e = NULL; aus->n = 0;
    if (stirbt(d, "LIST")) return TOT;
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    const char *fl = env(d, "FAILLIST");
    if (fl && strcmp(v, fl) == 0) {
        const char *flag = VERB(a, d->o.test_hier ? d->o.test_hier : ".", "/faillist.on");
        if (access(flag, F_OK) == 0) return A(a, 451, "451 read error");
    }
#ifdef KERN_LOESCHEN   /* test_unlesbar gibt es nur in Fassungen mit Löschen */
    { struct stat us; if (env(d, "UNLESBAR") && !env(d, "UNLESBAR_LISTE_GEHT") && stat(r, &us) == 0 && test_unlesbar(d, &us)) return A(a, 451, "451 Invalid argument"); }   /* Test: wie #3005 */
#endif
    int f = 0;
    antwort erg = liste_lesen(d, a, v, r, aus, &f);
    if (erg.code >= 400 && rechte_fehler(f)) {           /* NEU 1.0.9: privater Ordner - einmal als Besitzer */
        liste_auftrag x = { d, a, v, r, aus, erg, f };
        if (als_besitzer_nochmal(d, a, v, liste_tu, &x, NULL)) return x.erg;
        aus->e = NULL; aus->n = 0;
    }
    return erg;
}
/* NEU 1.7 (Hänger beim Nachschauen 08.12.2026): der zuletzt begonnene Ordner - für die Zeile "Nachschauen läuft seit ..." im Protokoll.
 * Nur zur Fehlersuche; unter einer eigenen kurzen Sperre, nie unter einer fremden. */
static pthread_mutex_t g_zuletzt_m = PTHREAD_MUTEX_INITIALIZER;
static char g_zuletzt[240];
/* NEU 1.8 (Arbeitsplan R1, #1391: 858 Wartezeilen über 4,8 h, immer "/mnt/usb0" - Hänger oder nur ein sehr großes Laufwerk? Aus dem
 * Protokoll nicht zu unterscheiden): Zähler der begonnenen Ordnerlisten - steht in der Wartezeile; bleibt er stehen, hängt das Lesen. */
static long g_ordner_zahl;
long zugriff_ordner_zahl(void) { return __atomic_load_n(&g_ordner_zahl, __ATOMIC_RELAXED); }
void zugriff_zuletzt(char *aus, size_t n)
{
    if (!aus || !n) return;
    pthread_mutex_lock(&g_zuletzt_m); snprintf(aus, n, "%s", g_zuletzt); pthread_mutex_unlock(&g_zuletzt_m);
}
/* NEU 2.1 (G1): siehe zugriff.h. TEST_LISTE_SPAETER_AB=<n>: ab wie vielen Einträgen, TEST_LISTE_SPAETER_ALLE=1: überall statt nur auf USB (beides nur Tests) */
static bool g_spaeter; static long g_direkt, g_einzeln, g_art_ok, g_art_falsch;
void zugriff_groessen_spaeter(bool an) { if (an) { __atomic_store_n(&g_direkt, 0, __ATOMIC_RELAXED); __atomic_store_n(&g_einzeln, 0, __ATOMIC_RELAXED); __atomic_store_n(&g_art_ok, 0, __ATOMIC_RELAXED); __atomic_store_n(&g_art_falsch, 0, __ATOMIC_RELAXED); } __atomic_store_n(&g_spaeter, an, __ATOMIC_RELEASE); }
void zugriff_art_geprueft(bool stimmt) { __atomic_add_fetch(stimmt ? &g_art_ok : &g_art_falsch, 1, __ATOMIC_RELAXED); }
/* Stichprobe: nennt das Dateisystem bei den ersten 8 Ordnern und 8 Dateien die richtige Art? Nein -> für den Rest des Nachschauens wieder einzeln */
static bool art_stimmt(arena *t, const char *r, char **namen, int n)
{
    int z[2] = { 0, 0 };
    for (int i = 0; i < n && (z[0] < 8 || z[1] < 8); i++) {
        const unsigned char art = (unsigned char)namen[i][-1]; const int k = art == DT_DIR ? 1 : art == DT_REG ? 0 : -1; struct stat st;
        if (k < 0 || z[k] >= 8) continue;
        z[k]++;
        if (lstat(VERB(t, r, "/", namen[i]), &st) != 0) { if (errno == ENOENT) continue; return false; }
        if (k ? !S_ISDIR(st.st_mode) : !S_ISREG(st.st_mode)) { zugriff_art_geprueft(false); __atomic_store_n(&g_spaeter, false, __ATOMIC_RELEASE); return false; }
    }
    return true;
}
static bool groessen_spaeter(const char *v, int n)
{
    static int ab = 0; static bool alle;
    if (!ab) { const char *e = getenv("TEST_LISTE_SPAETER_AB"); alle = getenv("TEST_LISTE_SPAETER_ALLE") != NULL; ab = e && atoi(e) > 0 ? atoi(e) : 256; }
    return n >= ab && v && (alle || !strncmp(v, "/mnt/usb", 8)) && __atomic_load_n(&g_spaeter, __ATOMIC_ACQUIRE);
}
/* die Ordnerliste selbst (bis 1.0.8 in d_liste); *fehler = errno, wenn es an einem Systemaufruf scheiterte */
static antwort liste_lesen(dz *d, arena *a, const char *v, const char *r, kdliste *aus, int *fehler)
{
    *fehler = 0;
    pthread_mutex_lock(&g_zuletzt_m); snprintf(g_zuletzt, sizeof g_zuletzt, "%s", v ? v : ""); pthread_mutex_unlock(&g_zuletzt_m);
    __atomic_add_fetch(&g_ordner_zahl, 1, __ATOMIC_RELAXED);   /* NEU 1.8 (R1) */
    {   /* NEU 1.8 (R1): nur Test - TEST_LISTE_WARTEN_MS bremst jede Ordnerliste; TEST_LISTE_HAENGT=<Pfad> lässt genau diese hängen (5 s) */
        static int warten = -1; static const char *haengt = NULL;
        if (warten < 0) { const char *e = getenv("TEST_LISTE_WARTEN_MS"); haengt = getenv("TEST_LISTE_HAENGT"); warten = e ? atoi(e) : 0; }
        if (warten > 0) usleep((useconds_t)warten * 1000);
        if (haengt && v && !strcmp(v, haengt)) sleep(5);
    }
    aus->e = NULL; aus->n = 0;
    DIR *dir = opendir(r);
    for (int n = 0; !dir && voruebergehend(errno) && n < 3; n++) { usleep(50000); dir = opendir(r); }   /* NEU 1.6 (#899): vorübergehend -> nochmal */
    if (!dir) { *fehler = errno; return A(a, 550, VERB(a, "550 ", strerror(errno))); }
    /* NEU 1.2 (RAM bei wiederholtem Nachschauen): Namensliste und Pfade je Eintrag nur hier gebraucht - eigener Speicher, unten frei.
     * Bis 1.1 lagen sie im Speicher des Aufrufers (beim Nachschauen: des Kerns, bis zum Programmende). Namen und Liste bleiben in a. */
    arena *t = arena_neu();
    sliste namen = {0};
    struct dirent *de;
    for (;;) {
        errno = 0;
        if (!(de = readdir(dir))) break;
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
        {   size_t nl = strlen(de->d_name); char *q = a_hole(a, nl + 2);   /* NEU 2.1 (G1): vor dem Namen steht die Art, wie sie das Verzeichnis nennt (DT_...) - bleibt so beim Sortieren dabei */
            q[0] = (char)de->d_type; memcpy(q + 1, de->d_name, nl + 1); sl_add(t, &namen, q + 1); }
        if ((namen.n & 63) == 0 && zugriff_abbruch_fn && zugriff_abbruch_fn(zugriff_abbruch_ctx)) {   /* NEU 1.5 (Codex 607): Zählen wird angehalten */
            closedir(dir); arena_frei(t); *fehler = EINTR; return A(a, 451, "451 abgebrochen"); }
    }
    int lesefehler = errno;                    /* NEU 1.1 (S3): Fehler beim Lesen der Liste nicht verschlucken */
    closedir(dir);
    if (lesefehler) { arena_frei(t); *fehler = lesefehler; return A(a, 451, VERB(a, "451 ", strerror(lesefehler))); }
    if (d->o.sortiert && namen.n > 1) qsort(namen.e, (size_t)namen.n, sizeof(char *), vergleiche);
    aus->e = a_hole(a, sizeof(kdatei) * (size_t)(namen.n + 2));
    bool spaeter = groessen_spaeter(v, namen.n);
    if (spaeter && getenv("TEST_LISTE_ART_FALSCH")) { const bool letzte = getenv("TEST_LISTE_ART_FALSCH")[0] == '2'; int z = -1;   /* nur Test: 1 = der erste Ordner gilt als Datei, 2 = die letzte Datei als Ordner (hinter der Stichprobe) */
        for (int i = 0; i < namen.n; i++) if (namen.e[i][-1] == (letzte ? DT_REG : DT_DIR)) { z = i; if (!letzte) break; }
        if (z >= 0) ((char *)namen.e[z])[-1] = letzte ? DT_DIR : DT_REG; }
    if (spaeter) spaeter = art_stimmt(t, r, (char **)namen.e, namen.n);
    /* wie LIST: zuerst "." und ".." */
    const char *pkt[2] = { ".", ".." };
    for (int i = 0; i < 2; i++) { aus->e[aus->n].name = pkt[i]; aus->e[aus->n].ordner = true; aus->n++; }
    for (int i = 0; i < namen.n; i++) {
        if ((i & 63) == 63 && zugriff_abbruch_fn && zugriff_abbruch_fn(zugriff_abbruch_ctx)) {   /* NEU 1.5 (Codex 607) */
            aus->n = 0; aus->e = NULL; arena_frei(t); *fehler = EINTR; return A(a, 451, "451 abgebrochen"); }
        const char *vv = strcmp(v, "/") == 0 ? VERB(t, "/", namen.e[i]) : VERB(t, v, "/", namen.e[i]);
        unsigned char art = spaeter ? (unsigned char)namen.e[i][-1] : DT_UNKNOWN;
        if (art == DT_DIR || art == DT_REG) {   /* NEU 2.1 (G1): keine einzelne Nachfrage */
            kdatei *e = &aus->e[aus->n++]; e->name = namen.e[i]; e->link = fake(d, vv); e->ordner = !e->link && art == DT_DIR; e->groesse = art == DT_DIR ? 0 : GROESSE_OFFEN;
            __atomic_add_fetch(&g_direkt, 1, __ATOMIC_RELAXED); continue; }
        if (spaeter) __atomic_add_fetch(&g_einzeln, 1, __ATOMIC_RELAXED);
        const char *rv = VERB(t, r, "/", namen.e[i]);
        struct stat st;
        if (lstat(rv, &st) != 0) {
            if (errno == ENOENT) continue;     /* inzwischen weg - wie vorher */
            aus->n = 0; aus->e = NULL;         /* NEU 1.1 (S3): Eintrag nicht lesbar -> Liste unvollständig = Fehler */
            *fehler = errno; arena_frei(t);
            return A(a, 451, VERB(a, "451 ", strerror(*fehler)));
        }
        kdatei *e = &aus->e[aus->n++];
        e->name = namen.e[i];
        e->link = S_ISLNK(st.st_mode) || fake(d, vv);
        e->ordner = !e->link && S_ISDIR(st.st_mode);
        e->groesse = (S_ISDIR(st.st_mode) && d->o.ordnergroesse_null) ? 0 : (long long)st.st_size;
    }
    arena_frei(t);
    return A(a, 226, "226 done");
}

static antwort d_lies(zugriff *z, arena *a, const char *pfad, const unsigned char **daten, size_t *n)
{
    dz *d = z->zustand;
    *daten = NULL; *n = 0;
    if (STIRBT(d, VERB(a, "RETR ", pfad))) return TOT;
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    antwort nein;
    FILE *f = lesend_auf(d, a, v, r, &nein);             /* 1.0.9: bei fehlenden Rechten einmal als Besitzer */
    if (!f) return nein;
    /* NEU 1.6 (Fundament, Codex 610 Risiko 5, Kandidat für #866): Größe vorher erfragen und genau einmal in den Endspeicher lesen.
     * Bisher wuchs ein Zwischenpuffer durch Verdoppeln und wurde danach noch einmal kopiert - eine große Datei kostete so kurzzeitig bis
     * zum Dreifachen ihrer Größe an Arbeitsspeicher. Ergebnis und Fehlerverhalten bleiben gleich; ist die Datei beim Lesen gewachsen
     * (oder die Größe unbekannt), gilt der bisherige Weg. */
    struct stat fst;
    if (!fstat(fileno(f), &fst) && S_ISREG(fst.st_mode) && fst.st_size >= 0 && (unsigned long long)fst.st_size < (unsigned long long)SIZE_MAX / 2) {
        size_t sz = (size_t)fst.st_size, gl = 0, gk;
        /* Prüfung 627 (P3): a_hole bricht bei fehlendem Speicher das Programm ab - vorher probieren, dann wie bisher "451 kein Speicher" */
        void *probe = malloc(sz + 1);
        if (!probe) { fclose(f); return A(a, 451, "451 kein Speicher"); }
        free(probe);
        unsigned char *ad = a_hole(a, sz + 1);
        while (gl < sz && (gk = fread(ad + gl, 1, sz - gl, f)) > 0) gl += gk;
        int mehr = (gl == sz && !ferror(f)) ? fgetc(f) : EOF;
        if (mehr == EOF) {
            int lf = ferror(f);
            fclose(f);
            if (lf) return A(a, 451, "451 Lesefehler");
            ad[gl] = 0;
            *daten = ad; *n = gl;
            return A(a, 226, "226 done");
        }
        /* Codex 611 (P2): beim Lesen gewachsen - nur den ZUWACHS in einen eigenen Puffer, dann einmal zusammensetzen (Spitze etwa
         * 2x Größe + Zuwachs statt bisher bis zu 3x; nicht nochmal von vorn) */
        size_t tc = 65536, tl = 0, tk; unsigned char *tb = malloc(tc);
        if (!tb) { fclose(f); return A(a, 451, "451 kein Speicher"); }
        tb[tl++] = (unsigned char)mehr;
        while ((tk = fread(tb + tl, 1, tc - tl, f)) > 0) {
            tl += tk;
            if (tl == tc) { unsigned char *nb = realloc(tb, tc * 2); if (!nb) { free(tb); fclose(f); return A(a, 451, "451 kein Speicher"); } tb = nb; tc *= 2; }
        }
        int lf2 = ferror(f);
        fclose(f);
        if (lf2) { free(tb); return A(a, 451, "451 Lesefehler"); }
        unsigned char *ganz = a_hole(a, gl + tl + 1);
        memcpy(ganz, ad, gl); memcpy(ganz + gl, tb, tl); free(tb);
        *daten = ganz; *n = gl + tl;
        return A(a, 226, "226 done");
    }
    size_t cap = 65536, len = 0; unsigned char *b = malloc(cap); size_t k;
    if (!b) { fclose(f); return A(a, 451, "451 kein Speicher"); }
    while ((k = fread(b + len, 1, cap - len, f)) > 0) {
        len += k;
        if (len == cap) { unsigned char *nb = realloc(b, cap * 2); if (!nb) { free(b); fclose(f); return A(a, 451, "451 kein Speicher"); } b = nb; cap *= 2; }
    }
    int lesefehler = ferror(f);                    /* NEU 1.1 (Codex-Prüfung 26.10.): Lesefehler nie als Teilinhalt melden */
    fclose(f);
    if (lesefehler) { free(b); return A(a, 451, "451 Lesefehler"); }
    unsigned char *ad = a_hole(a, len + 1); memcpy(ad, b, len); free(b);
    *daten = ad; *n = len;
    return A(a, 226, "226 done");
}

/* NEU 1.1 (S2): nur den Dateianfang lesen (für die Erkennung von PS5 Cleanup an jedem Ort).
 * Eine Verknüpfung wird nicht verfolgt. Nur lesen - auch im PS5-Bau. */
/* NEU 1.0.6 Fix (30.10.2026, Speicheranzeige auf da_Chris86s PS5: 151 MB nach dem Nachschauen): bis 1.0.6 wurde jede ELF für die
 * Suche nach der eigenen Kennung GANZ eingelesen und blieb im Speicher (orbit_store.elf: 65 MB). Jetzt in Stücken zu 1 MB. */
static antwort d_enthaelt(zugriff *z, arena *a, const char *pfad, const void *m, size_t ml, bool *ja)
{
    dz *d = z->zustand;
    *ja = false;
    if (STIRBT(d, VERB(a, "RETR ", pfad))) return TOT;
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    errno = 0;
    if (!ist_datei(r) && !rechte_fehler(errno)) return A(a, 550, "550 no");
    if (ml == 0 || ml > 4096) return A(a, 501, "501 Muster");
    antwort nein;
    FILE *f = lesend_auf(d, a, v, r, &nein);             /* 1.0.9: bei fehlenden Rechten einmal als Besitzer */
    if (!f) return nein;
    enum { STUECK = 1 << 20 };
    unsigned char *b = malloc(STUECK + ml);
    if (!b) { fclose(f); return A(a, 451, "451 kein Speicher"); }
    size_t rest = 0, k;
    while (!*ja && (k = fread(b + rest, 1, STUECK, f)) > 0) {
        size_t n = rest + k;
        if (n >= ml && basis_suche(b, n, m, ml)) *ja = true;
        rest = n < ml - 1 ? n : ml - 1;                /* Überlappung: die Kennung kann über eine Stückgrenze gehen */
        memmove(b, b + n - rest, rest);
    }
    int lesefehler = ferror(f);
    fclose(f); free(b);
    if (lesefehler && !*ja) return A(a, 451, "451 Lesefehler");
    return A(a, 226, "226 done");
}
/* NEU 1.9 (Rückmeldungen #2031/#2162, 1.8, FW 13.60): das Nachschauen hing 8-9 Minuten beim Lesen EINER Programmdatei auf einem USB-Stick -
 * ein read() kam minutenlang nicht zurück, die Zeitgrenze fürs Programmlesen (60 s, zwischen zwei Stücken) griff deshalb nicht. Auf USB-Laufwerk
 * und erweitertem Speicher liest jetzt ein eigener Faden; kommt ein Stück nicht in LESE_FRIST_S Sekunden, gilt die Datei als nicht lesbar und
 * das Laufwerk für LESE_SPERRE_S Sekunden als "antwortet nicht" (weitere Dateien dort werden dann nicht mehr gelesen). Der Faden räumt sich
 * selbst auf, sobald sein read() irgendwann zurückkommt. Nur lesen - an der Datei ändert sich nichts. */
#include <time.h>
#define LESE_FRIST_S 20
#define LESE_SPERRE_S 300
typedef struct { pthread_mutex_t m; pthread_cond_t cv; int fd; unsigned char *b; size_t n; ssize_t k; int err; bool angefragt, fertig, ende; long haengt_ms; } lese_hilfe;   /* haengt_ms: nur Test (LESE_HAENGT_MS) */
static void *lh_lauf(void *x)
{
    lese_hilfe *h = x;
    pthread_mutex_lock(&h->m);
    for (;;) {
        while (!h->angefragt && !h->ende) pthread_cond_wait(&h->cv, &h->m);
        if (h->ende) break;
        h->angefragt = false;
        long hg = h->haengt_ms; h->haengt_ms = 0;
        pthread_mutex_unlock(&h->m);
        if (hg > 0) { struct timespec w = { hg / 1000, (hg % 1000) * 1000000L }; nanosleep(&w, NULL); }   /* Test: ein read(), das nicht zurückkommt */
        ssize_t k; do k = read(h->fd, h->b, h->n); while (k < 0 && errno == EINTR);
        int e = errno;
        pthread_mutex_lock(&h->m);
        h->k = k; h->err = e; h->fertig = true; pthread_cond_broadcast(&h->cv);
    }
    pthread_mutex_unlock(&h->m);
    close(h->fd); free(h->b);   /* der Faden gehört sich selbst: erst er räumt auf - auch, wenn der Lesende längst aufgegeben hat */
    pthread_cond_destroy(&h->cv); pthread_mutex_destroy(&h->m); free(h);
    return NULL;
}
static pthread_mutex_t lese_sperre_m = PTHREAD_MUTEX_INITIALIZER;
/* NEU 2.0 (28.12.2026): je Laufwerk eine Sperre - seit mehrere Laufwerke zugleich gelesen werden, können auch zwei zugleich hängen (vorher hob die Sperre
 * des zweiten die des ersten auf). Beide Aufrufe nur unter lese_sperre_m */
static struct { char wurzel[32]; time_t bis; } lese_sperren[8];
static bool lese_gesperrt(const char *w) { time_t j = time(NULL); for (int i = 0; i < 8; i++) if (lese_sperren[i].bis > j && !strcmp(lese_sperren[i].wurzel, w)) return true; return false; }
static void lese_sperren_setzen(const char *w, time_t bis)
{
    int p = 0;   /* schon da, sonst der Platz, dessen Sperre am ehesten endet */
    for (int i = 0; i < 8; i++) { if (!strcmp(lese_sperren[i].wurzel, w)) { p = i; break; } if (lese_sperren[i].bis < lese_sperren[p].bis) p = i; }
    snprintf(lese_sperren[p].wurzel, sizeof lese_sperren[p].wurzel, "%s", w); lese_sperren[p].bis = bis;
}
static bool lese_wurzel(const char *v, char *w, size_t wn)   /* "/mnt/usb3/..." -> "/mnt/usb3"; nur USB-Laufwerk und erweiterter Speicher */
{
    if (strncmp(v, "/mnt/usb", 8) && strncmp(v, "/mnt/ext", 8)) return false;
    const char *e = strchr(v + 5, '/'); size_t l = e ? (size_t)(e - v) : strlen(v);
    if (l + 1 > wn) return false;
    memcpy(w, v, l); w[l] = 0; return true;
}
static antwort d_stuecke_mit_frist(dz *d, arena *a, int fd, const char *wurzel, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c)
{
    lese_hilfe *h = calloc(1, sizeof *h);
    unsigned char *b = h ? malloc(stueck) : NULL;
    if (!h || !b) { free(h); free(b); close(fd); return A(a, 451, "451 kein Speicher"); }
    pthread_mutex_init(&h->m, NULL); pthread_cond_init(&h->cv, NULL);
    h->fd = fd; h->b = b; h->n = stueck;
    const char *th = env(d, "LESE_HAENGT_MS"), *tf = env(d, "LESE_FRIST_MS");   /* nur Test */
    if (th) h->haengt_ms = atol(th);
    long frist_ms = tf ? atol(tf) : LESE_FRIST_S * 1000L;
    pthread_t t;
    if (basis_faden(&t, lh_lauf, h) != 0) { pthread_cond_destroy(&h->cv); pthread_mutex_destroy(&h->m); free(b); free(h); close(fd); return A(a, 451, "451 kein Faden"); }
    pthread_detach(t);
    volatile bool los = true; bool frist_um = false; ssize_t k = 0; int err = 0;
    pthread_mutex_lock(&h->m);
    while (los) {
        h->fertig = false; h->angefragt = true; pthread_cond_broadcast(&h->cv);
        struct timespec bis; clock_gettime(CLOCK_REALTIME, &bis);
        bis.tv_sec += frist_ms / 1000; bis.tv_nsec += (frist_ms % 1000) * 1000000L; if (bis.tv_nsec >= 1000000000L) { bis.tv_sec++; bis.tv_nsec -= 1000000000L; }
        while (!h->fertig) if (pthread_cond_timedwait(&h->cv, &h->m, &bis) == ETIMEDOUT && !h->fertig) { frist_um = true; break; }
        if (frist_um) break;
        k = h->k; err = h->err;
        if (k <= 0) break;
        pthread_mutex_unlock(&h->m);
        VERSUCHE { los = weiter(c, b, (size_t)k); }   /* der Faden wartet solange - b gehört in dieser Zeit dem Lesenden */
        FANGE { pthread_mutex_lock(&h->m); h->ende = true; pthread_cond_broadcast(&h->cv); pthread_mutex_unlock(&h->m); WEITERWERFEN(); } ENDE_VERSUCHE;   /* Abbruch im Rückruf: Faden freigeben */
        pthread_mutex_lock(&h->m);
    }
    h->ende = true; pthread_cond_broadcast(&h->cv);
    pthread_mutex_unlock(&h->m);   /* ab hier gehört h dem Faden (er räumt auf) - nicht mehr anfassen */
    if (frist_um) {
        pthread_mutex_lock(&lese_sperre_m);
        lese_sperren_setzen(wurzel, time(NULL) + LESE_SPERRE_S);
        pthread_mutex_unlock(&lese_sperre_m);
        return A(a, 451, VERB(a, "451 Laufwerk antwortet nicht (", wurzel, ")"));
    }
    if (k < 0) return A(a, 451, VERB(a, "451 ", strerror(err)));
    if (los) weiter(c, NULL, 0);
    return A(a, 226, "226 done");
}
/* NEU 1.0.7 (03.11.2026): stückweise lesen mit Rückruf (Codex-Prüfung 59: abbrechbar zwischen zwei Stücken). Ohne Verknüpfung am Ende. */
static antwort d_stuecke(zugriff *z, arena *a, const char *pfad, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c)
{
    dz *d = z->zustand;
    if (STIRBT(d, VERB(a, "RETR ", pfad))) return TOT;
    if (stueck == 0) return A(a, 501, "501 Stück");
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    char wurzel[32]; bool aussen = lese_wurzel(v, wurzel, sizeof wurzel);   /* NEU 1.9 (#2031/#2162) */
    if (aussen) {
        pthread_mutex_lock(&lese_sperre_m);
        bool gesperrt = lese_gesperrt(wurzel);
        pthread_mutex_unlock(&lese_sperre_m);
        if (gesperrt) return A(a, 451, VERB(a, "451 Laufwerk antwortet nicht (", wurzel, ")"));
    }
    int fd = datei_oeffnen(d, a, v, r, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);   /* Codex-Prüfung 73: eine FIFO blockiert sonst schon beim Öffnen */
    if (fd < 0 && zugriff_kein_wechsel && rechte_fehler(errno)) return A(a, 552, "552 nur als Besitzer");   /* NEU 2.0 (28.12.2026) */
    if (fd < 0) return A(a, 550, VERB(a, "550 ", strerror(errno)));
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) { close(fd); return A(a, 550, "550 no"); }
    if (aussen) return d_stuecke_mit_frist(d, a, fd, wurzel, stueck, weiter, c);
    unsigned char *b = malloc(stueck);
    if (!b) { close(fd); return A(a, 451, "451 kein Speicher"); }
    ssize_t k; bool los = true;
    while (los && (k = read(fd, b, stueck)) != 0) {
        if (k < 0) { if (errno == EINTR) continue; int f = errno; free(b); close(fd); return A(a, 451, VERB(a, "451 ", strerror(f))); }
        los = weiter(c, b, (size_t)k);
    }
    free(b); close(fd);
    if (los) weiter(c, NULL, 0);
    return A(a, 226, "226 done");
}
/* NEU 1.0.8 (Arbeitsplan 2.1): n Bytes ab Stelle ab lesen (Spielname im exFAT-Abbild). Nur lesen, Verknüpfung am Ende nicht verfolgen. */
static antwort d_lies_ab(zugriff *z, arena *a, const char *pfad, long long ab, size_t n, unsigned char *ziel, size_t *len)
{
    dz *d = z->zustand;
    *len = 0;
    if (STIRBT(d, VERB(a, "RETR ", pfad))) return TOT;
    if (ab < 0) return A(a, 501, "501 Stelle");
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    int fd = datei_oeffnen(d, a, v, r, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);   /* Codex-Prüfung 73: eine FIFO blockiert sonst schon beim Öffnen */
    if (fd < 0) return A(a, 550, VERB(a, "550 ", strerror(errno)));
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) { close(fd); return A(a, 550, "550 no"); }
    if (lseek(fd, (off_t)ab, SEEK_SET) == (off_t)-1) { int f = errno; close(fd); return A(a, 451, VERB(a, "451 ", strerror(f))); }
    size_t got = 0; ssize_t k = 0;
    while (got < n) {
        k = read(fd, ziel + got, n - got);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) break;
        got += (size_t)k;
    }
    int fehler = k < 0 ? errno : 0;
    close(fd);
    if (fehler) return A(a, 451, VERB(a, "451 ", strerror(fehler)));
    *len = got;
    return A(a, 226, "226 done");
}
static antwort d_kopf(zugriff *z, arena *a, const char *pfad, size_t n, const unsigned char **daten, size_t *len)
{
    dz *d = z->zustand;
    *daten = NULL; *len = 0;
    if (STIRBT(d, VERB(a, "KOPF ", pfad))) return TOT;
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    int fd = datei_oeffnen(d, a, v, r, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);   /* Codex-Prüfung 73: eine FIFO blockiert sonst schon beim Öffnen */
    if (fd < 0) return A(a, 550, VERB(a, "550 ", strerror(errno)));
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) { close(fd); return A(a, 550, "550 no"); }
    if (st.st_size > 0 && (unsigned long long)st.st_size + 1 < n) n = (size_t)st.st_size + 1;   /* F-111: nicht mehr Platz holen, als die Datei hat (Playdens Liste: 4 MB für ein paar KB) */
    unsigned char *b = a_hole(a, n + 1);
    size_t got = 0; ssize_t k = 0;
    while (got < n && (k = read(fd, b + got, n - got)) > 0) got += (size_t)k;
    int fehler = k < 0 ? errno : 0;
    close(fd);
    if (fehler) return A(a, 451, VERB(a, "451 ", strerror(fehler)));
    *daten = b; *len = got;
    return A(a, 226, "226 done");
}

/* ---------------------------------------------------------------- schreiben / löschen */
#ifdef KERN_LOESCHEN
/* NEU 1.1 (S4): Löschen gegen veränderte Verknüpfungen und Einbindungen abgesichert.
 *  - Jeder Ordner auf dem Weg zum Ziel wird ohne Verknüpfung geöffnet (O_NOFOLLOW): wurde ein Teil
 *    des Weges inzwischen gegen eine Verknüpfung getauscht, schlägt das Öffnen fehl - nichts gelöscht.
 *  - Gelöscht wird relativ zum geöffneten Ordner (unlinkat), nie über einen Pfadtext.
 *  - Ein Ordner wird nur gelöscht, wenn weder er selbst noch irgendetwas darin eine Einbindung
 *    (anderes Dateisystem / Mount-Punkt) ist. Das wird VOR dem ersten Löschen ganz geprüft.
 *  - Verknüpfungen im Baum werden nie verfolgt, nur selbst entfernt.
 *  - Rechte (SITE CHMOD) nur für echte Dateien/Ordner, nie für eine Verknüpfung (würde ihr Ziel ändern). */
static int einbindung(int pfd, int fd);
/* NEU 1.1.1 (Sicherheitsfix 17.11.2026, Rückmeldungen #9 FW 13.20, #13 und #15 FW 13.60: jedes Löschen "550 Bad file descriptor [Schritt:
 * Weg zum Ziel öffnen ...]"): welcher Aufruf auf dem Weg zum Ziel scheiterte - Aufruf, Ordner, Name, Rückgabewert, Fehlernummer. Hängt an
 * der Schritt-Angabe im Protokoll. Nur Text, ändert keine Entscheidung. Ursache des "Bad file descriptor" war, dass die SDK-Stubs einen
 * Fehler als positive Zahl zurückgaben (bau/ps5_systemaufrufe.h) - mit dieser Angabe steht künftig der echte Grund im Protokoll. */
static _Thread_local char g_aufruf[300];
static void aufruf_merken(const char *ruf, const char *ordner, const char *name, long r, int e)
{
    snprintf(g_aufruf, sizeof g_aufruf, "%s(%s%s%s) = %ld, errno %d: %s", ruf, ordner && ordner[0] ? ordner : "/", name ? ", " : "", name ? name : "",
             r, e, strerror(e ? e : EIO));
}
/* NEU 1.1 (Codex-Prüfung 26.10.2026): Ein Wechsel des Dateisystems ist auf dem Weg zum Ziel nur an den
 * bekannten Speicherwurzeln erlaubt (/user, /system_data, M.2, USB-Erweiterung, USB-Sticks). Jede andere
 * Einbindung (z. B. ein anderer Ordner zusätzlich unter /mnt/ext1/... eingehängt) -> abgelehnt, nichts verändert. */
static bool speicherwurzel(const char *weg)
{
    /* /system_ex NEU 1.0.7: nur für leere Einhängeordner von ShadowMount (kern_schutz.c sm_leerer_ordner) - eingehängte lehnt einbindung() ab */
    static const char *w[] = { "/mnt", "/user", "/system_data", "/mnt/ext0", "/mnt/ext1", "/system_ex", NULL };   /* /mnt: reiner Sammelordner */
    for (int i = 0; w[i]; i++) if (strcmp(weg, w[i]) == 0) return true;
    return strncmp(weg, "/mnt/usb", 8) == 0 && weg[8] >= '0' && weg[8] <= '9' && weg[9] == 0;
}
/* An einer Speicherwurzel nur ein echtes Dateisystem, keine Umleitung eines anderen Ordners (nullfs/unionfs). */
static bool speicherwurzel_echt(int fd, const char *weg)
{
    if (!speicherwurzel(weg)) return false;
#ifndef __linux__
    struct statfs sf;
    if (fstatfs(fd, &sf) != 0) { aufruf_merken("fstatfs", weg, NULL, -1, errno); return false; }
    if (strcmp(sf.f_fstypename, "nullfs") == 0 || strcmp(sf.f_fstypename, "unionfs") == 0) return false;
#else
    (void)fd;
#endif
    return true;
}
/* NEU 1.0.9: Besitzer-Wechsel beim Löschen (siehe oben "Besitzer-Wechsel"). Nur während DELE, RMD und RMDA mit einem Ziel im erlaubten
 * Bereich (d_befehl setzt g_besitzer_frei) - nie bei SITE CHMOD, STOR oder den Test-Nachbildungen. Jeder Schritt (Ordner öffnen, Eintrag
 * ansehen, Eintrag entfernen) erst wie bisher; scheitert er an fehlenden Rechten, einmal als Besitzer des Ordners fd, dann als Besitzer
 * des Eintrags (z. B. Datei in einem Ordner mit Sticky-Bit). Jeder Wechsel zählt beim Ziel des Befehls (SITE PRIVAT-LISTE?, W). */
static _Thread_local bool g_besitzer_frei = false;
static _Thread_local dz *g_dz = NULL;
static _Thread_local const char *g_ziel = NULL;
enum { B_OEFFNEN, B_STAT, B_WEG };
typedef struct { int art, fd; const char *name; int flags; struct stat *st; int erg, fehler; } bauftrag;
static int b_einmal(bauftrag *b)
{
    int r;
    if (b->art == B_OEFFNEN) r = openat(b->fd, b->name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);   /* wie kind_ordner */
    else if (b->art == B_STAT) r = fstatat(b->fd, b->name, b->st, AT_SYMLINK_NOFOLLOW);
    else r = unlinkat(b->fd, b->name, b->flags);
    b->erg = r; b->fehler = r < 0 ? errno : 0;
    return r;
}
/* NEU 1.0.10 (PS5-Test 13.11.2026 07:44, Diagnose-Fassung): der Wechsel je Einzelschritt öffnet auf der PS5 zwar den privaten Ordner,
 * der so geöffnete Ordner ist danach aber unbrauchbar ("Ziel geöffnet, Angaben nicht lesbar: Bad file descriptor") - wie schon am
 * 12.11.2026 12:46 und 19:49. Darum gibt es ihn nicht mehr: ein Schritt, der an fehlenden Rechten scheitert, meldet das einfach, und
 * DELE/RMD/RMDA gehen dann in EINEM Durchgang als Besitzer (privat_weg), wo jede Datei innerhalb des Wechsels geöffnet UND benutzt wird
 * (bis jetzt nur im Test erzwungen: PRIVAT_NUR_DURCHGANG). */
static int bschritt(int art, int fd, const char *name, int flags, struct stat *st)
{
    if (zugriff_rechte_kaputt) { errno = EPERM; return -1; }   /* Zurückwechseln ging nicht: nichts mehr anfassen */
    bauftrag b = { art, fd, name, flags, st, -1, 0 };
    if (b_einmal(&b) >= 0) return b.erg;
    errno = b.fehler;
    return -1;
}
static int eltern_oeffnen(dz *d, arena *a, const char *v, const char **blatt)
{
    *blatt = NULL;
    g_aufruf[0] = 0;
    const char *w = d->o.wurzel[0] ? d->o.wurzel : "/";
    int fd = open(w, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) { int e = errno; aufruf_merken("open", NULL, w, fd, e); errno = e; return -1; }
    ps5c_ordner_merken(fd, w);
    char *kopie = a_kopie(a, v), *sp = NULL;
    char *teil = strtok_r(kopie, "/", &sp);
    if (!teil) { close(fd); errno = EINVAL; return -1; }          /* "/" selbst nie */
    char weg[4096]; weg[0] = 0;
    for (;;) {
        char *naechster = strtok_r(NULL, "/", &sp);
        if (!naechster) { *blatt = teil; return fd; }
        size_t lw = strlen(weg), lt = strlen(teil);
        if (lw + lt + 2 > sizeof weg) { close(fd); errno = ENAMETOOLONG; return -1; }
        const char *darueber = a_kopie(a, weg);                  /* NEU 1.1.1: nur für den Aufruf-Text */
        weg[lw] = '/'; memcpy(weg + lw + 1, teil, lt + 1);
        /* NEU 1.1.1 (Sicherheitsfix): den Teil erst im Ordner fd ansehen (ohne Verknüpfung) - der danach geöffnete Ordner muss genau dieser
         * sein (Gerät und Knoten). So führt kein falscher Datei-Griff weiter, egal woher er käme (bis 1.1: SDK-Stubs lieferten einen Fehler
         * als "gültigen" Griff, z. B. 2 = stderr). */
        struct stat ks;
        if (fstatat(fd, teil, &ks, AT_SYMLINK_NOFOLLOW) != 0) { int e = errno; aufruf_merken("fstatat", darueber, teil, -1, e); close(fd); errno = e; return -1; }
        if (!S_ISDIR(ks.st_mode)) { aufruf_merken("fstatat", darueber, teil, 0, S_ISLNK(ks.st_mode) ? ELOOP : ENOTDIR); close(fd); errno = S_ISLNK(ks.st_mode) ? ELOOP : ENOTDIR; return -1; }
        /* NEU 1.0.9: ein Teil des Weges im erlaubten Bereich darf als Besitzer geöffnet werden (privater Ordner) */
        int nfd = (g_besitzer_frei && besitzer_erlaubt(weg)) ? bschritt(B_OEFFNEN, fd, teil, 0, NULL) : openat(fd, teil, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (nfd < 0) { int e = errno; aufruf_merken("openat", darueber, teil, nfd, e); close(fd); errno = e; return -1; }
        struct stat ns;
        if (fstat(nfd, &ns) != 0) { int e = errno; aufruf_merken("fstat", weg, NULL, -1, e); close(nfd); close(fd); errno = e; return -1; }
        if (ns.st_dev != ks.st_dev || ns.st_ino != ks.st_ino) {
            /* nicht der angesehene Ordner: abgelehnt. nfd bewusst NICHT schließen - stammt er nicht von uns, gehört er einem anderen Teil
             * des Programms (mit bau/ps5_systemaufrufe.h kommt das nicht mehr vor; dann wäre es ein inzwischen getauschter Ordner) */
            aufruf_merken("openat", darueber, teil, nfd, ESTALE); close(fd); errno = ESTALE; return -1;
        }
        int ein = einbindung(fd, nfd);
        close(fd);
        if (ein < 0 || (ein > 0 && !speicherwurzel_echt(nfd, weg))) { int e = ein < 0 ? errno : EXDEV; close(nfd); errno = e; return -1; }
        fd = nfd; teil = naechster;
    }
}
/* 1 = fd (Ordner) ist eine Einbindung gegenüber pfd, 0 = nein, -1 = Fehler */
static int einbindung(int pfd, int fd)
{
    struct stat a, b;
    if (fstat(pfd, &a) != 0) { aufruf_merken("fstat", "Ordner darüber", NULL, -1, errno); return -1; }
    if (fstat(fd, &b) != 0) { aufruf_merken("fstat", "Ordner", NULL, -1, errno); return -1; }
    if (a.st_dev != b.st_dev) return 1;
#ifdef __linux__
#ifdef STATX_ATTR_MOUNT_ROOT
    struct statx sx;
    if (statx(fd, "", AT_EMPTY_PATH, STATX_BASIC_STATS, &sx) == 0 && (sx.stx_attributes_mask & STATX_ATTR_MOUNT_ROOT) && (sx.stx_attributes & STATX_ATTR_MOUNT_ROOT)) return 1;
#endif
#else
    struct statfs fa, fb;
    if (fstatfs(pfd, &fa) != 0) { aufruf_merken("fstatfs", "Ordner darüber", NULL, -1, errno); return -1; }
    if (fstatfs(fd, &fb) != 0) { aufruf_merken("fstatfs", "Ordner", NULL, -1, errno); return -1; }
    if (strcmp(fa.f_mntonname, fb.f_mntonname) != 0) return 1;   /* z. B. nullfs: gleiche Geräte-Nr., anderer Mount */
#endif
    return 0;
}
/* NEU 1.1 (Codex-Prüfung 321): ist r (echter Pfad) selbst ein Einhängepunkt? Aus der Einhängeliste des Systems (wie titel_laeuft in
 * plattform_ps5.c) - braucht keinen geöffneten Ordner, gilt also auch, wenn die PS5 den geöffneten Ordner als unbrauchbar meldet.
 * 1 = ja, 0 = nein, -1 = Liste nicht lesbar. Test am PC: EINGEHAENGT=<Ordner> (genau dieser Ordner steht in der Liste). */
static int ist_einhaengepunkt(dz *d, const char *v, const char *r)
{
    const char *t = env(d, "EINGEHAENGT");
    if (t && !strcmp(v, t)) return 1;
#ifdef __linux__
    FILE *f = fopen("/proc/self/mounts", "r");
    if (!f) return -1;
    char z[4096], ziel[4096]; int ja = 0;
    while (!ja && fgets(z, sizeof z, f)) {
        const char *s = strchr(z, ' '); if (!s) continue; s++;
        size_t j = 0;
        for (; *s && *s != ' ' && j + 1 < sizeof ziel; s++) {
            if (s[0] == '\\' && s[1] >= '0' && s[1] <= '7' && s[2] >= '0' && s[2] <= '7' && s[3] >= '0' && s[3] <= '7') { ziel[j++] = (char)((s[1] - '0') * 64 + (s[2] - '0') * 8 + (s[3] - '0')); s += 3; }
            else ziel[j++] = *s;
        }
        ziel[j] = 0;
        if (!strcmp(ziel, r)) ja = 1;
    }
    fclose(f);
    return ja;
#else
    struct statfs *m = NULL;
    int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return -1;
    for (int i = 0; i < n; i++) if (!strcmp(m[i].f_mntonname, r)) return 1;
    return 0;
#endif
}
/* NEU 1.1 (Codex-Prüfung 318, zugriff.h "SITE ORT?"): derselbe Weg wie beim Löschen - nur fragen. *fehler = errno, wenn ein Schritt an
 * einem Systemaufruf scheiterte (für den Besitzer-Weg). */
static antwort ort_pruefen(dz *d, arena *a, const char *v, int *fehler, bool im_wechsel)
{
    *fehler = 0;
    /* Codex-Prüfung 322 (1): die Einhängeliste ZUERST - vor jedem Öffnen. Ist v selbst eingehängt, ist es fremd, auch wenn sich der Ordner
     * gar nicht öffnen lässt; ist die Liste nicht lesbar, gilt der Ort als fremd (452) - dann beendet die Erkennung nichts */
    int ep = ist_einhaengepunkt(d, v, echt(d, a, v));
    if (ep > 0) return A(a, 451, "451 Einbindung");
    if (ep < 0) return A(a, 452, "452 Einhängeliste nicht lesbar");
    const char *bl; int pfd = eltern_oeffnen(d, a, v, &bl);
    if (pfd < 0) { int e = errno; *fehler = e; return A(a, (e == EXDEV || e == ELOOP || e == ENOTDIR || e == EMLINK) ? 451 : 550, VERB(a, e == EXDEV ? "451 Einbindung auf dem Weg: " : "550 ", strerror(e))); }
    struct stat st;
    if (fstatat(pfd, bl, &st, AT_SYMLINK_NOFOLLOW) != 0) { int e = errno; *fehler = e; close(pfd); return A(a, 550, VERB(a, "550 ", strerror(e))); }
    if (S_ISLNK(st.st_mode)) { close(pfd); return A(a, 451, "451 Verknüpfung"); }
    if (S_ISDIR(st.st_mode)) {
        int fd = openat(pfd, bl, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (fd < 0) { int e = errno; *fehler = e; close(pfd); return A(a, 550, VERB(a, "550 ", strerror(e))); }
        /* Codex-Prüfung 320: das PS5-Verhalten "geöffnet, aber unbrauchbar" (fstat: EBADF, 13.11.2026) - Test: OFFEN_UNBRAUCHBAR=<Name> */
        const char *tu = im_wechsel ? NULL : env(d, "OFFEN_UNBRAUCHBAR");
        int ein = (tu && !strcmp(tu, bl)) ? (errno = EBADF, -1) : einbindung(pfd, fd);
        int e = errno;
        close(fd); close(pfd);
        /* (Codex-Prüfung 321: die Einhängeliste ist oben schon gelesen - auch wenn der geöffnete Ordner unbrauchbar ist) */
        if (ein > 0) return A(a, 451, "451 Einbindung");
        if (ein < 0) { *fehler = e ? e : EBADF; return A(a, 550, VERB(a, "550 nicht prüfbar: ", strerror(e ? e : EBADF))); }
        return A(a, 200, "200 OK");
    }
    close(pfd);
    return A(a, 200, "200 OK");
}
typedef struct { dz *d; arena *a; const char *v; antwort r; int fehler; } ort_auftrag;
static bool ort_tu(void *c) { ort_auftrag *x = c; x->r = ort_pruefen(x->d, x->a, x->v, &x->fehler, true); return x->r.code < 500; }
static antwort d_ort_frage(dz *d, arena *a, const char *pfad)
{
    if (!pfad || pfad[0] != '/') return A(a, 550, "550 kein Pfad");
    const char *v = norm(a, pfad);
    /* Test: ein Pfad UNTER dem als eingehängt geltenden Ordner - auf der PS5 erkennt das der Weg (einbindung je Teil), am PC nachgestellt.
     * Der Ordner selbst geht durch die echte Prüfung (Einhängeliste, ist_einhaengepunkt). */
    const char *t = env(d, "EINGEHAENGT");
    if (t) { size_t l = strlen(t); if (!strncmp(v, t, l) && v[l] == '/') return A(a, 451, "451 Einbindung auf dem Weg"); }
    int f = 0;
    antwort r = ort_pruefen(d, a, v, &f, false);
    /* Codex-Prüfung 319 (2): ein privater Ordner auf dem Weg (gehört einem bekannten Programm) - wie beim Lesen einer Ordnerliste einmal als
     * sein Besitzer (als_besitzer_nochmal: nur im Ordner eines bekannten Programms, nie über eine Verknüpfung) */
    if (r.code >= 500 && rechte_fehler(f)) {
        ort_auftrag x = { d, a, v, r, f };
        if (als_besitzer_nochmal(d, a, v, ort_tu, &x, NULL)) return x.r;
    }
    return r;
}
/* NEU 1.1 (Codex-Prüfung 26.10.2026): Rechte eines Ordners nur über den geöffneten Ordner ändern - ohne Verknüpfung
 * geöffnet, derselbe wie geprüft, keine Einbindung. Lässt er sich nicht öffnen: abgelehnt (nie "im Zweifel ja"). */
static antwort ordner_chmod(arena *a, int pfd, const char *name, const struct stat *st)
{
    int fd = openat(pfd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return A(a, 550, VERB(a, "550 ", strerror(errno)));
    struct stat s2;
    antwort erg;
    if (fstat(fd, &s2) != 0 || s2.st_ino != st->st_ino || s2.st_dev != st->st_dev) erg = A(a, 550, "550 inzwischen getauscht - nicht veraendert");
    else if (einbindung(pfd, fd) != 0) erg = A(a, 550, "550 Einbindung - nicht veraendert");
    else if (fchmod(fd, 0777) != 0) erg = A(a, 550, VERB(a, "550 ", strerror(errno)));
    else erg = A(a, 200, "200 OK");
    close(fd);
    return erg;
}
/* (kind_ordner seit 1.0.9 in bschritt, B_OEFFNEN - dieselben Kennzeichen) */
/* Namen eines geöffneten Ordners (ohne . und ..); NULL bei Lesefehler */
/* NEU 1.0.10 (PS5-Test 13.11.2026 07:18: RMDA steam-223850.kept scheiterte mit "Resource temporarily unavailable", ohne dass zu sehen
 * war, an welchem Schritt): beim Löschen wird der ERSTE gescheiterte Schritt mit Name und Grund gemerkt und an die Antwort 550 gehängt
 * ("[Schritt: ...]"). Nur Text - am Ablauf ändert sich nichts. */
static _Thread_local char g_schritt[800];   /* 1.1.1: 800 statt 400 (mit Aufruf-Angabe) */
static void schritt(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void schritt(const char *fmt, ...)
{
    if (g_schritt[0]) return;   /* der erste Fehler zählt (der tiefste - die äußeren Ebenen melden danach nur noch weiter) */
    int e = errno;
    va_list ap; va_start(ap, fmt); vsnprintf(g_schritt, sizeof g_schritt, fmt, ap); va_end(ap);
    errno = e;
}
/* NEU 2.0 (#3005 und neun ältere Meldungen, da_Chris86 27.12.2026 "wie eine Bankkarte, bei der nur die Ecke abgesplittert ist"; schon 02.12.2026:
 * "alles andere muss sich sauber löschen lassen"): die PS5 öffnet einen Unterordner, antwortet beim Lesen der Namen aber mit "Invalid argument"
 * (vermutlich beschädigt). Bis 1.9 blieb deswegen der ganze gewählte Ordner stehen. Jetzt: alles andere wird wie immer geprüft und gelöscht; der
 * unlesbare Ordner wird nur mit rmdir versucht (die PS5 entfernt damit nie etwas mit Inhalt). Geht das nicht, bleiben nur er und die Ordner
 * darüber. Nur beim Lesen der Namen und nur EINVAL: fehlende Rechte, Einbindungen, Verknüpfungen und Getauschtes halten weiter alles an.
 * Gilt nur im Hauptweg von RMDA (g_unlesbar_ok), nicht beim Arbeiten als Besitzer in privaten Ordnern. */
static _Thread_local bool g_unlesbar_ok = false, g_unlesbar_jetzt = false;
static _Thread_local int g_unlesbar_n = 0, g_unlesbar_e = 0;
static _Thread_local char g_unlesbar_wo[600];
/* NEU 2.1 (F-128, #4089): Dateien, deren Löschen die PS5 ablehnt - bis 2.0 hörte das Löschen des ganzen Ordners bei der ersten auf */
static _Thread_local int g_datei_n = 0, g_datei_e = 0; static _Thread_local char g_datei_wo[600];
/* Prüfung 756 (P1): was beim Prüfen nicht lesbar war, wird beim Löschen nicht noch einmal gelesen - ließe es sich dann doch lesen, ginge sein nie geprüfter
 * Inhalt weg. Gemerkt über Gerät und Knoten; mehr als 32 = Stopp wie bisher. Umgekehrt (beim Prüfen lesbar, beim Löschen nicht) hält es weiter an.
 * Nur EINVAL: EIO ist ein Speicherfehler, der vorübergehen kann (P2) - dann bleibt wie bisher alles heil. */
static _Thread_local struct { dev_t dev; ino_t ino; } g_unlesbar_id[32]; static _Thread_local int g_unlesbar_id_n = 0;
static bool unlesbar_id(int fd, bool dazu)
{
    int e = errno; struct stat s; bool r = false;
    if (fstat(fd, &s) == 0) {
        for (int i = 0; i < g_unlesbar_id_n && !r; i++) r = g_unlesbar_id[i].dev == s.st_dev && g_unlesbar_id[i].ino == s.st_ino;
        if (!r && dazu && g_unlesbar_id_n < 32) { g_unlesbar_id[g_unlesbar_id_n].dev = s.st_dev; g_unlesbar_id[g_unlesbar_id_n++].ino = s.st_ino; r = true; }
    }
    errno = e; return r;
}
static _Thread_local int g_weg_ges = 0;   /* Prüfung 756 (P2): was dieser RMDA wirklich entfernt hat, auch als Besitzer (g_weg_n setzt der Besitzer-Weg zurück) */
static bool unlesbar_uebergehen(int e) { return g_unlesbar_ok && e == EINVAL; }
/* Prüfung 757 B1: auch auf den Wegen mit übernommenen Rechten oder als Besitzer (dort gilt g_unlesbar_ok nicht) wird ein in diesem Befehl schon
 * unlesbarer Ordner nie wieder gelesen - ließe er sich dann lesen, ginge sein nie geprüfter Inhalt weg. Dort hält er an wie bis 1.9 (EINVAL). */
static int unlesbar_halt(arena *a, const char *was, const char *pfad, int tiefe)
{
    errno = EINVAL; schritt("%s: Ordner war beim Prüfen nicht lesbar: %s", was, a_fmt(a, "%s (Tiefe %d)", pfad ? pfad : "privater Ordner", tiefe)); errno = EINVAL;
    return -1;
}
static void unlesbar_merken(const char *pfad, const char *name)
{
    if (g_unlesbar_n++ == 0) snprintf(g_unlesbar_wo, sizeof g_unlesbar_wo, "%s%s%s", pfad ? pfad : "", pfad && name ? "/" : "", name ? name : "");
}
/* NEU 2.1 (F-128): gemerkt und weiter mit dem Rest. Nicht bei Rechten (eigener Weg), nicht bei einem schreibgeschützten Laufwerk, und nach 200 solchen Dateien ist
 * Schluss (dann ist das Laufwerk weg oder kaputt) */
static bool datei_uebergehen(const char *pfad, const char *name, int e)
{
    if (!g_unlesbar_ok || rechte_fehler(e) || e == EROFS || g_datei_n >= 200) return false;
    if (g_datei_n++ == 0) { g_datei_e = e; snprintf(g_datei_wo, sizeof g_datei_wo, "%s%s%s", pfad ? pfad : "", pfad ? "/" : "", name); }
    unlesbar_merken(pfad, name);
    return true;
}
/* Test (nur Testfassung): UNLOESCHBAR=<Pfade mit : getrennt> - das Löschen dieser Dateien lehnt die PS5 ab (EINVAL wie bei #4089) */
static bool test_unloeschbar(int fd, const char *name)
{
    const char *t = g_dz ? env(g_dz, "UNLOESCHBAR") : NULL; char p[1024]; struct stat s, x;
    if (!t || fstatat(fd, name, &x, AT_SYMLINK_NOFOLLOW) != 0) return false;
    for (; *t; t += strcspn(t, ":"), t += *t == ':') {
        snprintf(p, sizeof p, "%.*s", (int)strcspn(t, ":"), t);
        if (lstat(p, &s) == 0 && s.st_dev == x.st_dev && s.st_ino == x.st_ino) return true;
    }
    return false;
}
/* Test (nur Testfassung): UNLESBAR=<Pfade mit : getrennt> - diese Ordner lassen sich öffnen, das Lesen antwortet EINVAL wie bei #3005 */
static bool test_unlesbar(dz *d, const struct stat *st)   /* UNLESBAR_EINMAL: nur das erste Lesen der Löschschicht scheitert (Prüfung 756) */
{
    const char *t = d ? env(d, "UNLESBAR") : NULL; char p[1024]; struct stat s;
    for (; t && *t; t += strcspn(t, ":"), t += *t == ':') {
        snprintf(p, sizeof p, "%.*s", (int)strcspn(t, ":"), t);
        if (stat(p, &s) == 0 && s.st_dev == st->st_dev && s.st_ino == st->st_ino) return true;
    }
    return false;
}
static sliste *namen_von(int fd, arena *a)
{
    { static int mal = 0; struct stat ts; if (g_dz && env(g_dz, "UNLESBAR") && fstat(fd, &ts) == 0 && test_unlesbar(g_dz, &ts) && (!env(g_dz, "UNLESBAR_EINMAL") || mal++ == 0)) { errno = EINVAL; return NULL; } }
    int d2 = dup(fd);
    if (d2 < 0) return NULL;
    DIR *dir = fdopendir(d2);
    if (!dir) { close(d2); return NULL; }
    rewinddir(dir);                            /* dup teilt die Leseposition - immer von vorn lesen */
    sliste *l = a_hole(a, sizeof *l);
    struct dirent *de;
    for (;;) {
        errno = 0;
        if (!(de = readdir(dir))) break;
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
        sl_add(a, l, a_kopie(a, de->d_name));
    }
    int e = errno; closedir(dir);
    if (e) { errno = e; return NULL; }
    return l;
}
#define SCHRITT_FEHLER(was, name) schritt("%s %s: %s", (was), (name), strerror(errno))
/* NEU 1.5 (Arbeitsplan Punkt 24a, #454: im Protokoll stand nur "vlc"): bei Teilen eines Ordners der volle Pfad und Besitzer, Rechte und
 * Datei-Sperren (chflags, nur auf der PS5 lesbar) des gescheiterten Teils. Nur Text - am Ablauf ändert sich nichts. */
static const char *rechte_text(arena *a, const struct stat *st)
{
    char sp[48] = "-";
#if defined(UF_IMMUTABLE) && defined(SF_IMMUTABLE)
    unsigned long f = (unsigned long)st->st_flags;
    snprintf(sp, sizeof sp, "%s%s%s%s", f & SF_IMMUTABLE ? "schg " : "", f & UF_IMMUTABLE ? "uchg " : "",
             f & SF_APPEND ? "sappnd " : "", f & UF_APPEND ? "uappnd " : "");
    size_t n = strlen(sp); if (n) sp[n - 1] = 0; else snprintf(sp, sizeof sp, "keine");
#endif
    return a_fmt(a, "Besitzer %u:%u, Rechte %03o, Sperren %s", (unsigned)st->st_uid, (unsigned)st->st_gid, (unsigned)(st->st_mode & 07777), sp);
}
static void schritt_r(arena *a, const char *was, const char *pfad, const char *name, const struct stat *st)
{
    int e = errno;
    const char *v = pfad ? VERB(a, pfad, "/", name) : name, *rt = st ? rechte_text(a, st) : NULL;
    if (rt) schritt("%s %s: %s (%s)", was, v, strerror(e), rt); else schritt("%s %s: %s", was, v, strerror(e));
    errno = e;
}
/* NEU 1.0.10 (PS5-Test 13.11.2026 13:36, RMDA /user/data/playden: nur "550 Input/output error" ohne Schritt): einen späteren Schritt an den
 * ersten anhängen ("...; dann: ...") - so steht im Protokoll auch, woran der letzte Versuch scheiterte. Nur Text. */
static void schritt_dazu(const char *was, const char *name)
{
    int e = errno;
    size_t n = strlen(g_schritt);
    if (n == 0) snprintf(g_schritt, sizeof g_schritt, "%s %s: %s", was, name ? name : "-", strerror(e ? e : EIO));
    else if (n + 8 < sizeof g_schritt) snprintf(g_schritt + n, sizeof g_schritt - n, "; dann: %s %s: %s", was, name ? name : "-", strerror(e ? e : EIO));
    errno = e;
}
/* NEU 1.0.10 (PS5-Test 13.11.2026 07:44): ein privater Teil IM zu löschenden Baum (z. B. Playdens games/<Spiel>.kept im Ordner von
 * Playden, der selbst root gehört) - dieser Teil wird als Ganzes in EINEM Durchgang als sein Besitzer geprüft (art 3) bzw. gelöscht
 * (art 2: Ordner samt Inhalt, 1: leerer Ordner, 0: Datei) - privat_weg, über den Pfad, ohne Verknüpfung, nur im Ordner eines bekannten
 * Programms. Nur, wenn der Schritt an fehlenden Rechten scheiterte und der Pfad bekannt ist (pfad != NULL: Befehl mit Besitzer-Wechsel,
 * nicht schon innerhalb eines Durchgangs). 0 = erledigt. */
static int privat_weg_x(dz *d, arena *a, const char *v, int art, const struct stat *soll, int eltern_fd);
/* soll: das Kind, wie es im Ordner fd beim Ansehen war; fd: der Ordner darüber (Codex-Prüfung 180 (1)) */
static int als_besitzer_teil(arena *a, const char *pfad, const char *name, int art, int e, const struct stat *soll, int fd)
{
    if (!pfad || !g_besitzer_frei || !g_dz || !rechte_fehler(e) || env(g_dz, "NUR_UEBERNAHME")) { errno = e; return -1; }
    const char *v = VERB(a, pfad, "/", name);
    const char *vorher = g_schritt[0] ? a_kopie(a, g_schritt) : NULL;
    g_schritt[0] = 0;
    int r = privat_weg_x(g_dz, a, v, art, soll, fd);
    int e2 = errno;
    if (r != 0 && !g_schritt[0] && vorher) snprintf(g_schritt, sizeof g_schritt, "%s", vorher);
    if (r == 0 && vorher) snprintf(g_schritt, sizeof g_schritt, "%s", "");   /* erledigt: der frühere Hinweis gilt nicht mehr */
    errno = r == 0 ? 0 : e2;
    return r;
}
/* Ordner name in fd als seinen Besitzer leeren, dann ohne Wechsel entfernen (der Ordner darüber gehört meist root); geht das nicht an
 * Rechten, als Besitzer des Ordners darüber (privat_weg_x art 1). Codex-Prüfung 180 (2). */
static int kind_ansehen(int fd, const char *name, struct stat *st);
static int ansehen_fehler(int e);
static bool fremd_privat(const struct stat *st, const char *name);
/* Codex-Prüfung 193 (1): den geleerten privaten Ordner name in fd entfernen, wenn root ihn nicht ansehen kann bzw. andere Angaben sieht.
 * Erst als Besitzer des Ordners darüber (art 1: prüft dort die gesehene Identität st; wurde getauscht, Stopp). Scheitert das nur an Rechten
 * (der Ordner darüber gehört root, der Besitzer des Kinds darf darin nichts entfernen; ein Wechsel auf root geht auf der PS5 nicht),
 * entfernt root den Ordner ohne Wechsel - das geht nur, solange er LEER ist. */
static int leer_weg_als_besitzer(arena *a, const char *pfad, const char *name, int e, const struct stat *st, int fd)
{
    g_art1_geprueft = false;
    if (als_besitzer_teil(a, pfad, name, 1, e, st, fd) == 0) return 0;
    int e1 = errno; bool gp = g_art1_geprueft; g_art1_geprueft = false;
    /* Codex-Prüfung 194: root nur, wenn der Besitzer eben genau diesen Ordner (st) bestätigt hat und nur das Entfernen an Rechten scheiterte -
     * nie, wenn schon der Wechsel abgelehnt wurde (z. B. ein eingetauschter Ordner eines anderen Besitzers) oder getauscht war (EAGAIN) */
    if (!rechte_fehler(e1) || !gp) { errno = e1; return -1; }
    if (bschritt(B_WEG, fd, name, AT_REMOVEDIR, NULL) == 0) { g_schritt[0] = 0; return 0; }
    int e2 = errno;
    SCHRITT_FEHLER("Löschen: geleerten Ordner ohne Wechsel entfernen", name);
    errno = e2 ? e2 : e1;
    return -1;
}
static int ordner_als_besitzer_weg(arena *a, const char *pfad, const char *name, int e, const struct stat *st, int fd)
{
    if (als_besitzer_teil(a, pfad, name, 4, e, st, fd) != 0) return -1;
    struct stat z;
    errno = 0;
    const char *tl = (g_besitzer_frei && g_dz) ? env(g_dz, "LEER_OHNE_GRUND") : NULL;   /* Test: wie auf der PS5 12:58 (nur Testfassung) */
    if ((tl && !strcmp(tl, name)) ? (errno = 0, 1) : kind_ansehen(fd, name, &z) != 0) {
        /* NEU 1.0.10 (PS5-Test 13.11.2026 12:58, /data/playden/user/game-settings-private): nach dem Leeren als Besitzer ließ sich der
         * private Ordner mit vollen Rechten nicht mehr ansehen bzw. zeigte andere Angaben - bisher Sicherheitsstopp. Jetzt entfernt ihn
         * der Besitzer des Ordners darüber (art 1: nur ein LEERER Ordner, mit der gesehenen Identität st geprüft - wurde getauscht, stoppt er). */
        int fe = errno; errno = fe; SCHRITT_FEHLER("Löschen: geleerten Ordner ansehen", name);
        return leer_weg_als_besitzer(a, pfad, name, ansehen_fehler(fe), st, fd);
    }
    if (!S_ISDIR(z.st_mode) || z.st_dev != st->st_dev || z.st_ino != st->st_ino) {
        if (S_ISDIR(z.st_mode) && fremd_privat(st, name)) {   /* privat: Angaben weichen ab - als Besitzer mit st prüfen und entfernen */
            schritt("Löschen: geleerter Ordner %s zeigt andere Angaben (privat)", name);
            return leer_weg_als_besitzer(a, pfad, name, EACCES, st, fd);
        }
        errno = EAGAIN;
        schritt("Löschen: geleerter Ordner %s anders als gesehen", name); return -1; }
    if (bschritt(B_WEG, fd, name, AT_REMOVEDIR, NULL) == 0) return 0;
    int e2 = errno;
    SCHRITT_FEHLER("Löschen: geleerten Ordner entfernen", name);
    return als_besitzer_teil(a, pfad, name, 1, e2, st, fd);
}
/* NEU 1.0.10 (PS5-Test 13.11.2026 08:19, RMDA steam-223850.kept): auch OHNE Wechsel lässt sich der private Ordner auf der PS5 öffnen,
 * das Geöffnete ist aber unbrauchbar (fstat: "Bad file descriptor") - der Wechsel war also nicht die (einzige) Ursache. Ein so
 * unbrauchbar geöffneter Ordner gilt jetzt als "fehlende Rechte": er geht dann wie jeder private Teil in EINEM Durchgang als sein
 * Besitzer (privat_weg - mit allen Prüfungen dort). Vorher: EAGAIN, Sicherheitsstopp ohne zweiten Versuch.
 * Das Ziel selbst (baum_weg_at) geht dabei gleich mit seiner gesehenen Identität und dem Ordner darüber (Codex-Prüfung 184).
 * Test: OFFEN_UNBRAUCHBAR=<Name> stellt das am PC nach (nur Testfassung, nur außerhalb des Durchgangs). */
static int offen_ansehen(int fd, const char *name, struct stat *st)
{
    const char *t = (g_besitzer_frei && g_dz) ? env(g_dz, "OFFEN_UNBRAUCHBAR") : NULL;
    if (t && name && !strcmp(t, name)) { errno = EBADF; return -1; }
    int r = fstat(fd, st);
    const char *t2 = (g_besitzer_frei && g_dz) ? env(g_dz, "OFFEN_ANDERS") : NULL;   /* Test: geöffnet mit anderen Angaben (PS5 12:25) */
    if (r == 0 && t2 && name && !strcmp(t2, name)) st->st_ino += 1000003;
    return r;
}
/* Fehler von offen_ansehen -> errno für den Aufrufer: unbrauchbar oder ohne Rechte = EACCES (dann als Besitzer), sonst EAGAIN wie bisher */
static int unbrauchbar(int e) { return (e == EBADF || rechte_fehler(e)) ? EACCES : EAGAIN; }
/* NEU 1.0.10 (PS5-Test 13.11.2026 12:25, Playden ganz löschen): auch die zweite Form desselben PS5-Verhaltens - ein privater Ordner (gehört
 * einem anderen Benutzer, z. B. Playden) lässt sich mit vollen Rechten öffnen, das Geöffnete zeigt aber ANDERE Angaben (Gerät/Knoten) als
 * eben angesehen ("Prüfen: game-settings-private inzwischen getauscht", der ganze Rest von /data/playden blieb). Bei einem solchen Ordner
 * geht es wie bei "unbrauchbar" als sein Besitzer weiter - der prüft dort mit dem eben angesehenen Ziel (soll), ob es wirklich derselbe
 * Ordner ist; wurde wirklich getauscht, stoppt er. Ordner, die uns selbst gehören: Stopp wie bisher. */
/* NEU 1.0.10 (PS5-Test 13.11.2026 12:50, Rest von /data/playden): dritte Form - im Ordner eines Programms ließ sich eine private Datei
 * (user/steam-device-id) mit vollen Rechten nicht einmal ansehen, die PS5 nannte keinen Grund (fstatat -1, errno 0). Ohne Grund, EBADF oder
 * fehlende Rechte gelten als "fehlende Rechte": der Ordner darüber wird dann als sein Besitzer geprüft bzw. gelöscht (die Aufrufer weiter
 * oben, mit seiner gesehenen Identität). Test: STAT_OHNE_GRUND=<Name> (nur Testfassung, nur außerhalb des Durchgangs). */
static int kind_ansehen(int fd, const char *name, struct stat *st)
{
    const char *t = (g_besitzer_frei && g_dz) ? env(g_dz, "STAT_OHNE_GRUND") : NULL;
    if (t && name && !strcmp(t, name)) { errno = 0; return -1; }
    errno = 0;
    return bschritt(B_STAT, fd, name, 0, st);
}
static int ansehen_fehler(int e) { return (e == 0 || e == EBADF || rechte_fehler(e)) ? EACCES : e; }
static bool fremd_privat(const struct stat *st, const char *name)
{
    if (!g_besitzer_frei || !S_ISDIR(st->st_mode)) return false;
    const char *t = g_dz ? env(g_dz, "OFFEN_ANDERS") : NULL;   /* Test: am PC gehört alles uns - so nachgestellt (nur Testfassung) */
    return st->st_uid != geteuid() || (t && name && !strcmp(t, name));
}
/* NEU 1.0.10 (PS5-Test 13.11.2026 23:35, RMDA /user/data/playden mit games/steam-205930, Rechte 0700, Besitzer 1): root kam in den privaten
 * Ordner scheinbar hinein (öffnen und Angaben stimmten), die Namensliste war dann aber die eines anderen Ordners ("ansehen pldmgr: No
 * error") - die vierte Form nach "nicht zu öffnen", "geöffnet, aber unbrauchbar" und "geöffnet mit anderen Angaben". Darum EINE Regel für
 * jede Tiefe und jedes Programm: ein Ordner, der einem anderen Benutzer gehört und in den Fremde nicht hineindürfen, wird nie als root
 * betreten - Prüfen und Leeren gehen gleich als sein Besitzer (dieselben Wege und Prüfungen wie bisher nach einem gescheiterten Versuch).
 * Scheitert das, bleibt der Ordner stehen (kein Versuch als root). Test: PRIVAT_DIREKT=<Name> (nur Testfassung). */
static bool privat_direkt(const struct stat *st, const char *name, const char *pfad)
{
    if (!g_besitzer_frei || !g_dz || !pfad || !S_ISDIR(st->st_mode)) return false;
    const char *t = env(g_dz, "PRIVAT_DIREKT");
    if (t && name && !strcmp(t, name)) return true;
    if (st->st_uid == 0 || st->st_uid == geteuid()) return false;
    return (st->st_mode & 0005) != 0005;
}
/* ganzen Baum prüfen, bevor etwas gelöscht wird: keine Einbindung, alles lesbar. pfad: Pfad von fd wie in den Befehlen (NULL = unbekannt).
 * Ein Teil, der an fehlenden Rechten scheitert (nicht zu öffnen, nicht zu lesen, Einträge nicht anzusehen), wird als sein Besitzer
 * geprüft (als_besitzer_teil art 3) - mit dem Kind und dem Ordner darüber, wie sie hier gesehen wurden. */
/* NEU 1.7 (PS5-Test 08.12.2026 22:31, Testordner X2 PPSA99402 "gemischte Besitzer"; Prüfung 650; da_Chris86: "PS5 Cleanup muss Herr über die
 * Konsole sein" - eine allgemeine Regel, keine Ausnahme je Tool): kommt PS5 Cleanup in einem Programm-Ordner an einem Ordner nicht weiter -
 * weder selbst noch als sein Besitzer (zum Beispiel ein Programm-Ordner mit einem root-Ordner 000 darin: das Programm kommt nicht in den
 * root-Ordner, root nicht in den Programm-Ordner) -, ÜBERNIMMT es ihn: es wird selbst Besitzer (chown, wie die Testumgebung auf der PS5 es
 * kann) und gibt sich die Besitzer-Rechte (u+rwx). Das geht auf jeder Ebene und für jeden Besitzer.
 * Nur: als root (Test: UEBERNAHME_TEST), nur in Programm-Ordnern (besitzer_erlaubt - nie Sony-Bereich), nie an einem Einhängepunkt (Gerät
 * wie der Ordner darüber und nicht in der Einhängeliste), nie an einer Verknüpfung (NOFOLLOW), nur genau der eben gesehene Ordner (Gerät,
 * Knoten - vor und nach der Übernahme). Bleibt er danach doch stehen (Fehler, nur prüfen), bekommt er Besitzer und Rechte zurück. */
static _Thread_local int g_weg_n = 0;   /* Codex-Prüfung 182: wie viel baum_loeschen wirklich entfernt hat (für "als Besitzer gelöscht") */
/* Besitzer wechseln über den Pfad (lchown, folgt keiner Verknüpfung): fchownat gibt es im PS5-SDK nur als rohen Aufruf ohne Fehlerauswertung
 * (bau/ps5_systemaufrufe.h) - lchown kommt aus libkernel. Vorher und nachher wird geprüft, dass es genau der gesehene Ordner ist. */
typedef struct { bool ja; uid_t uid; gid_t gid; mode_t modus; dev_t dev; ino_t ino; char echt[700]; } uebernahme_t;
static _Thread_local int g_uebernommen = 0;   /* so viele Ordner hat dieser Befehl übernommen (für das Protokoll) */
static void ue_grund(const char *pfad, const char *was)   /* NEU 1.7 (Prüfung 651 B1): an den gemerkten Schritt anhängen, nie still */
{
    size_t l = strlen(g_schritt);
    if (l + 40 < sizeof g_schritt) snprintf(g_schritt + l, sizeof g_schritt - l, "%sübernehmen %s: %s", l ? "; " : "", pfad ? pfad : "?", was);
}
static void zurueckgeben(int pfd, const char *name, const uebernahme_t *u)
{
    struct stat s;
    if (!u->ja) return;
    if (fstatat(pfd, name, &s, AT_SYMLINK_NOFOLLOW) != 0) { if (errno != ENOENT) ue_grund(u->echt, "Besitzer und Rechte nicht zurückgestellt (nicht ansehbar)"); return; }
    if (s.st_dev != u->dev || s.st_ino != u->ino || !S_ISDIR(s.st_mode)) { ue_grund(u->echt, "Besitzer und Rechte nicht zurückgestellt (anderer Ordner unter dem Namen)"); return; }
    if (fchmodat(pfd, name, u->modus, AT_SYMLINK_NOFOLLOW) != 0) ue_grund(u->echt, "Rechte nicht zurückgestellt");
    if ((s.st_uid != u->uid || s.st_gid != u->gid) && u->echt[0] && lchown(u->echt, u->uid, u->gid) != 0) ue_grund(u->echt, "Besitzer nicht zurückgestellt");
}
/* Rückgabe: geöffneter Ordner (>= 0) oder -1 (errno unverändert e, Grund im Schritt) */
static int uebernehmen(int pfd, const char *name, const struct stat *st, const char *pfad_kind, int e, uebernahme_t *u)
{
    u->ja = false;
    if (!g_dz || !pfad_kind || !rechte_fehler(e) || !S_ISDIR(st->st_mode) || env(g_dz, "EIGENRECHTE_AUS")) { errno = e; return -1; }
    if (!besitzer_erlaubt(pfad_kind)) { ue_grund(pfad_kind, "nicht in einem Programm-Ordner - nicht übernommen"); errno = e; return -1; }
    if (geteuid() != 0 && !env(g_dz, "UEBERNAHME_TEST")) { errno = e; return -1; }
    struct stat ps, jetzt;
    if (fstat(pfd, &ps) != 0 || ps.st_dev != st->st_dev) { ue_grund(pfad_kind, "eingehängt (anderes Gerät) - nicht übernommen"); errno = e; return -1; }
    { arena *ea = arena_neu(); const char *ec = echt(g_dz, ea, pfad_kind); int ep = ist_einhaengepunkt(g_dz, pfad_kind, ec);
      size_t el = strlen(ec); snprintf(u->echt, sizeof u->echt, "%s", ec); arena_frei(ea);
      if (ep == 1 || el >= sizeof u->echt) { u->echt[0] = 0; ue_grund(pfad_kind, ep == 1 ? "Einhängepunkt - nicht übernommen" : "Pfad zu lang - nicht übernommen"); errno = e; return -1; } }
    if (fstatat(pfd, name, &jetzt, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISDIR(jetzt.st_mode) || jetzt.st_dev != st->st_dev || jetzt.st_ino != st->st_ino) {
        ue_grund(pfad_kind, "inzwischen ein anderer Ordner - nicht übernommen"); errno = e; return -1; }
    u->uid = jetzt.st_uid; u->gid = jetzt.st_gid; u->modus = jetzt.st_mode & 07777; u->dev = jetzt.st_dev; u->ino = jetzt.st_ino;
    if (jetzt.st_uid != geteuid() && lchown(u->echt, geteuid(), getegid()) != 0) {
        char g[120]; snprintf(g, sizeof g, "Besitzer %u:%u, Rechte %03o: %s", (unsigned)jetzt.st_uid, (unsigned)jetzt.st_gid, (unsigned)u->modus, strerror(errno));
        ue_grund(pfad_kind, g); errno = e; return -1; }
    u->ja = true;
    {   /* Prüfung 651 B2: lchown geht über den Pfad - danach muss genau der gesehene Ordner uns gehören, sonst zurück und Stopp */
        struct stat nach; int ns = fstatat(pfd, name, &nach, AT_SYMLINK_NOFOLLOW);
        if (ns != 0 || nach.st_dev != u->dev || nach.st_ino != u->ino || nach.st_uid != geteuid()) {
            /* Prüfung 652 B2: zurückgestellt wird über den Pfad - also nur, wenn dort noch genau der gesehene Ordner liegt (sonst bekäme ein
             * fremder Ordner einen Besitzer, den er nie hatte); das Ergebnis steht im Protokoll */
            bool selber = ns == 0 && nach.st_dev == u->dev && nach.st_ino == u->ino;
            const char *g = "nach dem Besitzerwechsel liegt ein anderer Ordner unter dem Namen - nichts zurückgestellt, Stopp";
            if (selber) g = (nach.st_uid == u->uid && nach.st_gid == u->gid) || lchown(u->echt, u->uid, u->gid) == 0
                            ? "Besitzerwechsel hat nicht gegriffen - Besitzer wie vorher, Stopp" : "Besitzerwechsel hat nicht gegriffen, Besitzer nicht zurückgestellt - Stopp";
            u->ja = false; ue_grund(pfad_kind, g); errno = EAGAIN; return -1; }
    }
    int c = -1; struct stat so;
    if (fchmodat(pfd, name, u->modus | 0700, AT_SYMLINK_NOFOLLOW) != 0 || (c = bschritt(B_OEFFNEN, pfd, name, 0, NULL)) < 0
        || fstat(c, &so) != 0 || so.st_dev != u->dev || so.st_ino != u->ino || einbindung(pfd, c) != 0) {
        int e2 = errno; if (c >= 0) close(c);
        zurueckgeben(pfd, name, u);
        char g[120]; snprintf(g, sizeof g, "übernommen, danach öffnen: %s - Besitzer und Rechte zurück", strerror(e2)); ue_grund(pfad_kind, g);
        u->ja = false; errno = e; return -1; }
    g_uebernommen++;
    privat_merken(g_dz, 'U', (unsigned)u->uid, pfad_kind, 1);   /* Prüfung 651 B1: im Protokoll sichtbar (kern_privat_nachher) */
    return c;
}
static int baum_pruefen(int fd, arena *a, int tiefe, const char *pfad);
static int baum_loeschen(int fd, arena *a, int tiefe, const char *pfad);
/* NEU 1.9 (Rückmeldung #2308): gelöscht wird gerade in einem App-Ordner unter /user/data - dort dürfen gewöhnliche Dateien mit Steuerzeichen
 * im Namen mitgehen (wie kern_loeschen.c baum_geschuetzt_ebene). Gesetzt am Anfang jeder Löschung aus ihrem Pfad (unbekannt = nein). */
static bool g_steuer_datei_ok = false;
static bool steuer_bereich(const char *p) { return p && !strncmp(p, "/user/data/", 11) && p[11] && p[11] != '/'; }
static bool steuer_abbild(const char *n)
{
    static const char *const END[] = { ".exfat", ".ffpfs", ".ffpfsc", ".ffpkg", ".pfs", ".img", ".ufs", NULL };
    size_t l = strlen(n);
    for (int i = 0; END[i]; i++) { size_t m = strlen(END[i]); if (l >= m && !strncasecmp(n + l - m, END[i], m)) return true; }
    return false;
}
/* g_weg_n: oben bei pruefen_uebernommen (NEU 1.7) */
/* übernehmen, darin prüfen, Besitzer und Rechte zurück (das Löschen übernimmt später selbst noch einmal). 0 = geprüft */
static int pruefen_uebernommen(int fd, arena *a, int tiefe, const char *pfad, const char *name, const struct stat *st, int e)
{
    char vorher[390]; snprintf(vorher, sizeof vorher, "%s", g_schritt);
    uebernahme_t u; const char *kp = pfad ? VERB(a, pfad, "/", name) : NULL;
    int c = uebernehmen(fd, name, st, kp, e, &u);
    if (c < 0) { if (!g_schritt[0] || !strcmp(g_schritt, vorher)) snprintf(g_schritt, sizeof g_schritt, "%s", vorher); errno = e; return -1; }
    g_schritt[0] = 0;   /* Prüfung 652 B5: übernommen und geöffnet - scheitert es darin, zählt der neue Grund */
    const bool uo = g_unlesbar_ok; g_unlesbar_ok = false;   /* 2.0 (#3005): hier wie bisher */
    int r = baum_pruefen(c, a, tiefe + 1, kp);
    g_unlesbar_ok = uo;
    int e2 = errno; close(c);
    if (r == 0) g_schritt[0] = 0;   /* Prüfung 653 B5: erst leeren, dann zurückstellen - scheitert das, bleibt sein Grund stehen */
    zurueckgeben(fd, name, &u);
    if (r != 0) { errno = e2; return -1; }
    return 0;
}
/* übernehmen, leeren, entfernen; bleibt er stehen: Besitzer und Rechte zurück. 0 = weg */
static int loeschen_uebernommen(int fd, arena *a, int tiefe, const char *pfad, const char *name, const struct stat *st, int e)
{
    char vorher[390]; snprintf(vorher, sizeof vorher, "%s", g_schritt);
    uebernahme_t u; const char *kp = pfad ? VERB(a, pfad, "/", name) : NULL;
    int c = uebernehmen(fd, name, st, kp, e, &u);
    if (c < 0) { if (!g_schritt[0]) snprintf(g_schritt, sizeof g_schritt, "%s", vorher); errno = e; return -1; }
    g_schritt[0] = 0;   /* Prüfung 652 B5: wie oben */
    const bool uo = g_unlesbar_ok; g_unlesbar_ok = false;   /* 2.0 (#3005): hier wie bisher */
    int r = baum_loeschen(c, a, tiefe + 1, kp);
    g_unlesbar_ok = uo;
    int e2 = errno; close(c);
    if (r == 0 && bschritt(B_WEG, fd, name, AT_REMOVEDIR, NULL) == 0) { g_weg_n++, g_weg_ges++; g_schritt[0] = 0; return 0; }
    if (r == 0) { e2 = errno; SCHRITT_FEHLER("Löschen: übernommenen Ordner entfernen", kp); }
    zurueckgeben(fd, name, &u);
    errno = e2; return -1;
}
static int baum_pruefen(int fd, arena *a, int tiefe, const char *pfad)
{
    if (tiefe > 256) { errno = ELOOP; schritt("mehr als 256 Ordner ineinander (Tiefe %d)", tiefe); return -1; }   /* Codex-Prüfung 197 (3) */
    if (!g_unlesbar_ok && unlesbar_id(fd, false)) return unlesbar_halt(a, "Prüfen", pfad, tiefe);   /* Prüfung 757 B1 */
    sliste *l = namen_von(fd, a);
    if (!l && unlesbar_uebergehen(errno) && unlesbar_id(fd, true)) return 0;   /* NEU 2.0 (#3005): gemerkt - baum_loeschen versucht ihn nur mit rmdir */
    if (!l) { SCHRITT_FEHLER("Prüfen: Ordner lesen", a_fmt(a, "%s (Tiefe %d)", pfad ? pfad : "privater Ordner", tiefe)); return -1; }   /* 1.5: mit Pfad */
    for (int i = 0; i < l->n; i++) {
        struct stat st;
        {   /* Codex-Prüfung 202 (2), 203 (4): Namen mit Steuerzeichen sieht der Kern nicht (sitzung.c zerlege: "nie anfassen") - dann
             * darf auch die abgesicherte Löschung sie nicht mitnehmen: der ganze Ordner bleibt, mit Schritt-Angabe */
            bool sz = false;
            for (const unsigned char *q = (const unsigned char *)l->e[i]; *q; q++) if (*q < 0x20 || *q == 0x7F) sz = true;
            if (sz) {
                struct stat sst;   /* NEU 1.9 (#2308): eine gewöhnliche Datei in einem App-Ordner unter /user/data darf mit - sonst wie bisher */
                /* Prüfung 697 (P3): "Datei" wie im Kern (sitzung.c steuer_datei): alles außer Ordner und Verknüpfung */
                if (g_steuer_datei_ok && !steuer_abbild(l->e[i]) && fstatat(fd, l->e[i], &sst, AT_SYMLINK_NOFOLLOW) == 0
                    && !S_ISDIR(sst.st_mode) && !S_ISLNK(sst.st_mode)) continue;
                errno = EINVAL; schritt("Prüfen: Name mit Steuerzeichen in Tiefe %d - nichts gelöscht", tiefe); return -1; }
        }
        if (kind_ansehen(fd, l->e[i], &st) != 0) {   /* 1.0.9: bschritt; Rechte: der Aufrufer prüft diesen Ordner als Besitzer */
            int e = errno; if (e == ENOENT) continue;
            errno = e; schritt("Prüfen: ansehen %s: %s (Tiefe %d, %d Namen, in %s)", l->e[i], strerror(e), tiefe, l->n, pfad ? pfad : "privatem Ordner"); errno = ansehen_fehler(e); return -1; }   /* PS5 12:50: auch ohne Grund */
        if (!S_ISDIR(st.st_mode)) continue;
        if (privat_direkt(&st, l->e[i], pfad)) {   /* fremder privater Ordner: gleich als sein Besitzer prüfen */
            if (als_besitzer_teil(a, pfad, l->e[i], 3, EACCES, &st, fd) == 0) continue;
            if (pruefen_uebernommen(fd, a, tiefe, pfad, l->e[i], &st, EACCES) == 0) continue;   /* NEU 1.7 (X2) */
            schritt("Prüfen: privater Ordner %s als Besitzer %u: %s (%s)", pfad ? VERB(a, pfad, "/", l->e[i]) : l->e[i], (unsigned)st.st_uid, errno ? strerror(errno) : "ohne Grund", rechte_text(a, &st));
            return -1;
        }
        int c = bschritt(B_OEFFNEN, fd, l->e[i], 0, NULL);
        if (c < 0) {
            int e = errno;
            schritt_r(a, "Prüfen: öffnen", pfad, l->e[i], &st);
            if (als_besitzer_teil(a, pfad, l->e[i], 3, e, &st, fd) == 0) continue;   /* privater Teil: als sein Besitzer geprüft */
            /* NEU 1.5 (Punkt 6, Rückmeldung #454: Unterordner "vlc" ohne Rechte im gewählten Spielordner - das ganze Spiel blieb stehen;
             * da_Chris86 02.12.2026: „alles andere muss sich sauber löschen lassen“): der Ordner liegt in dem, was der Nutzer löschen will -
             * seine Rechte freigeben (ohne Verknüpfung, nur ein Ordner) und noch einmal öffnen. Einbindung und Tausch prüft der Weg unten wie
             * immer. Geht auch das nicht, bleibt es beim Stopp. */
            if (!rechte_fehler(e) || (g_dz && env(g_dz, "NUR_UEBERNAHME")) || fchmodat(fd, l->e[i], 0777, AT_SYMLINK_NOFOLLOW) != 0 || (c = bschritt(B_OEFFNEN, fd, l->e[i], 0, NULL)) < 0) {
                if (pruefen_uebernommen(fd, a, tiefe, pfad, l->e[i], &st, e) == 0) continue;   /* NEU 1.7 (X2) */
                errno = e; return -1; }
            g_schritt[0] = 0;   /* freigegeben und geöffnet - der gemerkte Schritt gilt nicht mehr */
        }
        struct stat so;
        if (offen_ansehen(c, l->e[i], &so) != 0) {   /* PS5 08:19: geöffnet, aber unbrauchbar - als sein Besitzer prüfen */
            int e = errno; close(c); errno = e;
            schritt_r(a, "Prüfen: geöffnet, Angaben nicht lesbar", pfad, l->e[i], &st);
            if (als_besitzer_teil(a, pfad, l->e[i], 3, unbrauchbar(e), &st, fd) == 0) continue;
            return -1;
        }
        if (so.st_dev != st.st_dev || so.st_ino != st.st_ino) {
            close(c);
            if (fremd_privat(&st, l->e[i])) {   /* PS5 12:25: privater Ordner, geöffnet mit anderen Angaben - als sein Besitzer prüfen (mit st) */
                schritt("Prüfen: %s geöffnet, aber anders als angesehen (privat)", l->e[i]);
                if (als_besitzer_teil(a, pfad, l->e[i], 3, EACCES, &st, fd) == 0) continue;
                return -1;
            }
            errno = EAGAIN; schritt("Prüfen: %s inzwischen getauscht", l->e[i]); return -1; }
        int e = einbindung(fd, c);
        if (e != 0) { close(c); if (e > 0) errno = EXDEV; schritt_r(a, "Prüfen: Einbindung", pfad, l->e[i], NULL); return -1; }
        int r = baum_pruefen(c, a, tiefe + 1, pfad ? VERB(a, pfad, "/", l->e[i]) : NULL);
        int s2 = errno; close(c); errno = s2;
        if (r) {
            if (als_besitzer_teil(a, pfad, l->e[i], 3, s2, &st, fd) == 0) continue;   /* darin an Rechten gescheitert: als Besitzer prüfen */
            if (pruefen_uebernommen(fd, a, tiefe, pfad, l->e[i], &st, s2) == 0) continue;   /* NEU 1.7 (X2) */
            return -1;
        }
    }
    return 0;
}
static int baum_loeschen(int fd, arena *a, int tiefe, const char *pfad)
{
    if (tiefe > 256) { errno = ELOOP; schritt("mehr als 256 Ordner ineinander (Tiefe %d)", tiefe); return -1; }   /* Codex-Prüfung 197 (3) */
    if (!g_unlesbar_ok && unlesbar_id(fd, false)) return unlesbar_halt(a, "Löschen", pfad, tiefe);   /* Prüfung 757 B1 */
    if (g_unlesbar_ok && unlesbar_id(fd, false)) { g_unlesbar_e = EINVAL; g_unlesbar_jetzt = true; return 0; }   /* NEU 2.0 (#3005): nichts darin angefasst - der Aufrufer versucht rmdir */
    sliste *l = namen_von(fd, a);
    if (!l) { SCHRITT_FEHLER("Löschen: Ordner lesen", a_fmt(a, "%s (Tiefe %d)", pfad ? pfad : "privater Ordner", tiefe)); return -1; }   /* 1.5: mit Pfad */
    /* NEU 1.7 (PS5-Test 08.12.2026 T9/T10; Hinweis des Longshot/Oberon-Entwicklers zu PPSA93339: "Dateien in cache/ - vor allem
     * longshot_swap.bin - lassen sich wegen ihrer Rechte nicht per FTP löschen", er rät zu chmod -R 777): ein Programm legt seinen Ordner
     * lesbar, aber ohne Schreibrecht an (0500). Dann darf nicht einmal es selbst darin etwas entfernen - bis 1.7 blieb der ganze Eintrag mit
     * Sicherheitsstopp stehen. Gehört der Ordner dem, der gerade löscht (sein Besitzer), gibt er sich die eigenen Rechte (u+rwx) - der Ordner
     * wird ohnehin gelöscht, Fremde bekommen nichts dazu. Fremde Ordner: unverändert. NEU 1.7 (#1293): ein root-Ordner (PS5 Cleanup ist
     * root, also sein Besitzer) bekommt dieselben Rechte - aber nur in einem Programmordner (besitzer_erlaubt, nie Sony-Bereich). */
    {
        struct stat so;
        /* Test: EIGENRECHTE_AUS (nur Testfassung) - für Prüfungen, die einen auch als Besitzer nicht leerbaren Ordner brauchen (Codex-Prüfung 185) */
        if (!(g_dz && env(g_dz, "EIGENRECHTE_AUS")) && fstat(fd, &so) == 0 && S_ISDIR(so.st_mode) && so.st_uid == geteuid()
            && (so.st_uid != 0 || (pfad && besitzer_erlaubt(pfad))) && (so.st_mode & 0700) != 0700) {
            if (fchmod(fd, (so.st_mode & 07777) | 0700) != 0) { SCHRITT_FEHLER("Löschen: eigene Rechte am Ordner setzen", a_fmt(a, "%s (Tiefe %d, %s)", pfad ? pfad : "privater Ordner", tiefe, rechte_text(a, &so))); return -1; }
        }
    }
    /* NEU 1.5 (Rückmeldung #744, Saladin; auf der PS5 nachgestellt 03.12.2026): den Ordner einer Homebrew-App erkennt der Besitzer-Weg an
     * sce_sys/param.json (homebrew_app_ordner). Wurde sce_sys zuerst gelöscht, galt der Ordner danach nicht mehr als App - der private Ordner
     * darin (PS5X360: phone-camera) ließ sich nicht mehr als sein Besitzer löschen, und übrig blieb ein Rest, den kein Lauf mehr erkennt.
     * Darum sce_sys immer zuletzt: bis zum Schluss (und auch nach einem Stopp unterwegs) bleibt der Ordner als App erkennbar. Nur die
     * Reihenfolge - was gelöscht wird, ändert sich nicht. Test: SCE_SYS_ZUERST (nur Testfassung) stellt die Lese-Reihenfolge der PS5 nach. */
    if (g_dz && env(g_dz, "SCE_SYS_ZUERST"))
        for (int i = 1; i < l->n; i++)
            if (!strcmp(l->e[i], "sce_sys")) { const char *s = l->e[i]; memmove(&l->e[1], &l->e[0], sizeof l->e[0] * (size_t)i); l->e[0] = s; break; }
    for (int i = 0; i + 1 < l->n; i++)
        if (!strcmp(l->e[i], "sce_sys")) { const char *s = l->e[i]; memmove(&l->e[i], &l->e[i + 1], sizeof l->e[0] * (size_t)(l->n - 1 - i)); l->e[l->n - 1] = s; break; }
    for (int i = 0; i < l->n; i++) {
        struct stat st;
        if (kind_ansehen(fd, l->e[i], &st) != 0) {   /* 1.0.9: bschritt */
            int e = errno; if (e == ENOENT) continue;
            errno = e; schritt("Löschen: ansehen %s: %s (Tiefe %d, %d Namen, in %s)", l->e[i], strerror(e), tiefe, l->n, pfad ? pfad : "privatem Ordner"); errno = ansehen_fehler(e); return -1; }   /* PS5 12:50: auch ohne Grund */
        if (S_ISDIR(st.st_mode)) {
            if (privat_direkt(&st, l->e[i], pfad)) {   /* fremder privater Ordner: gleich als sein Besitzer leeren, dann entfernen */
                if (ordner_als_besitzer_weg(a, pfad, l->e[i], EACCES, &st, fd) == 0) { g_weg_ges++; continue; }
                if (loeschen_uebernommen(fd, a, tiefe, pfad, l->e[i], &st, EACCES) == 0) { g_weg_ges++; continue; }   /* NEU 1.7 (X2) */
                schritt("Löschen: privater Ordner %s als Besitzer %u: %s (%s)", pfad ? VERB(a, pfad, "/", l->e[i]) : l->e[i], (unsigned)st.st_uid, errno ? strerror(errno) : "ohne Grund", rechte_text(a, &st));
                return -1;
            }
            int c = bschritt(B_OEFFNEN, fd, l->e[i], 0, NULL);
            if (c < 0) {
                int e = errno;
                schritt_r(a, "Löschen: öffnen", pfad, l->e[i], &st);
                if (ordner_als_besitzer_weg(a, pfad, l->e[i], e, &st, fd) == 0) { g_weg_ges++; continue; }   /* privater Teil: als sein Besitzer geleert, dann entfernt */
                if (loeschen_uebernommen(fd, a, tiefe, pfad, l->e[i], &st, e) == 0) { g_weg_ges++; continue; }   /* NEU 1.7 (X2) */
                return -1;
            }
            struct stat so;
            if (offen_ansehen(c, l->e[i], &so) != 0) {   /* PS5 08:19: geöffnet, aber unbrauchbar - als sein Besitzer leeren, dann entfernen */
                int e = errno; close(c); errno = e;
                schritt_r(a, "Löschen: geöffnet, Angaben nicht lesbar", pfad, l->e[i], &st);
                if (ordner_als_besitzer_weg(a, pfad, l->e[i], unbrauchbar(e), &st, fd) == 0) { g_weg_ges++; continue; }
                return -1;
            }
            if (so.st_dev != st.st_dev || so.st_ino != st.st_ino) {
                close(c);
                if (fremd_privat(&st, l->e[i])) {   /* PS5 12:25: wie beim Prüfen - als sein Besitzer leeren, dann entfernen (mit st) */
                    schritt("Löschen: %s geöffnet, aber anders als angesehen (privat)", l->e[i]);
                    if (ordner_als_besitzer_weg(a, pfad, l->e[i], EACCES, &st, fd) == 0) { g_weg_ges++; continue; }
                    return -1;
                }
                errno = EAGAIN; schritt("Löschen: %s inzwischen getauscht", l->e[i]); return -1; }
            int e = einbindung(fd, c);                 /* nochmal: inzwischen eingebunden? */
            if (e != 0) { close(c); if (e > 0) errno = EXDEV; schritt_r(a, "Löschen: Einbindung", pfad, l->e[i], NULL); return -1; }
            const int un0 = g_unlesbar_n; g_unlesbar_jetzt = false;
            int r = baum_loeschen(c, a, tiefe + 1, pfad ? VERB(a, pfad, "/", l->e[i]) : NULL);
            int s2 = errno; close(c); errno = s2;
            if (r == 0 && g_unlesbar_jetzt) {   /* NEU 2.0 (#3005): nicht lesbar - nur ein leerer Ordner geht mit rmdir, sonst bleibt er */
                g_unlesbar_jetzt = false;
                if (bschritt(B_WEG, fd, l->e[i], AT_REMOVEDIR, NULL) == 0) g_weg_n++, g_weg_ges++; else unlesbar_merken(pfad, l->e[i]);
                continue;
            }
            if (r == 0 && g_unlesbar_n > un0) continue;   /* NEU 2.0: darin blieb einer übrig - dieser Ordner ist nicht leer */
            if (r) {
                if (ordner_als_besitzer_weg(a, pfad, l->e[i], s2, &st, fd) == 0) { g_weg_ges++; continue; }   /* darin an Rechten gescheitert: als Besitzer weiter */
                if (loeschen_uebernommen(fd, a, tiefe, pfad, l->e[i], &st, s2) == 0) { g_weg_ges++; continue; }   /* NEU 1.7 (X2) */
                return -1;
            }
            if (bschritt(B_WEG, fd, l->e[i], AT_REMOVEDIR, NULL) != 0) {
                int e2 = errno;
                schritt_r(a, "Löschen: Ordner entfernen", pfad, l->e[i], &st);
                if (als_besitzer_teil(a, pfad, l->e[i], 1, e2, &st, fd) == 0) { g_weg_ges++; continue; }
                return -1;
            }
            g_weg_n++, g_weg_ges++;
        }
        else if ((test_unloeschbar(fd, l->e[i]) ? (errno = EINVAL, -1) : bschritt(B_WEG, fd, l->e[i], 0, NULL)) != 0) {   /* Datei oder Verknüpfung selbst */
            int e2 = errno; const bool neu = !g_schritt[0];
            if (e2 == ENOENT) continue;   /* NEU 2.1 (F-128): inzwischen schon weg */
            schritt_r(a, "Löschen: Datei entfernen", pfad, l->e[i], &st);
            if (als_besitzer_teil(a, pfad, l->e[i], 0, e2, &st, fd) == 0) { g_weg_ges++; continue; }
            if (datei_uebergehen(pfad, l->e[i], e2)) { if (neu) g_schritt[0] = 0; continue; }   /* NEU 2.1 (F-128, #4089) */
            return -1;
        }
        else g_weg_n++, g_weg_ges++;
    }
    return 0;
}
/* NEU 1.7 (Prüfung 646 B2): gehört das Ziel root und ist PS5 Cleanup root (dann ist es selbst der Besitzer)? Am PC ist der Testbenutzer
 * nicht root - ALS_ROOT_ZIEL=<Name> (nur Testfassung, env) stellt dort "root-Ordner, wir sind root" nach, damit der root-Weg prüfbar ist. */
static bool root_eigen(const struct stat *st, const char *name)
{
    const char *t = g_dz ? env(g_dz, "ALS_ROOT_ZIEL") : NULL;
    if (t && name && !strcmp(t, name)) return st->st_uid == geteuid();
    return st->st_uid == 0 && geteuid() == 0;
}
/* Ordner name in pfd samt Inhalt entfernen (wie shutil.rmtree: auf eine Verknüpfung = Fehler). rg/ralt/rst (NEU 1.7, Prüfung 646 B3):
 * hat der root-Weg die Rechte des Ziels geöffnet - die Hülle baum_weg_at stellt sie zurück, falls der Ordner stehen bleibt */
static int baum_weg_at_kern(int pfd, const char *name, const char *pfad, bool *rg, mode_t *ralt, struct stat *rst)   /* pfad: Pfad von name wie im Befehl (NULL = unbekannt) */
{
    g_steuer_datei_ok = steuer_bereich(pfad);   /* NEU 1.9 (#2308) */
    g_unlesbar_id_n = 0;   /* Prüfung 757 B1: je Befehl neu */
    struct stat st;
    if (bschritt(B_STAT, pfd, name, 0, &st) != 0) { SCHRITT_FEHLER("Ziel ansehen", name); return -1; }   /* 1.0.9: bschritt */
    if (S_ISLNK(st.st_mode)) { errno = ELOOP; SCHRITT_FEHLER("Ziel ist eine Verknüpfung", name); return -1; }
    if (!S_ISDIR(st.st_mode)) { errno = ENOTDIR; SCHRITT_FEHLER(PS5C_ZIEL_KEIN_ORDNER, name); return -1; }
    /* Codex-Prüfung 217: auch das Ziel selbst - ein fremder privater Ordner wird nie als root geöffnet (privat_direkt), gleich als Besitzer */
    const bool direkt = privat_direkt(&st, name, pfad);
    int fd = direkt ? -1 : bschritt(B_OEFFNEN, pfd, name, 0, NULL);
    /* NEU 1.7 (#1293; auf der PS5 belegt 08.12.2026 mit eigenem Testordner: root-Ordner mit Rechten 000 - root kommt nicht hinein, setzt
     * als Besitzer die Rechte auf 700 und kommt dann hinein). Ordner von App-Benutzern laufen über den Besitzer-Weg (Wechsel); der nimmt
     * root aber ausdrücklich aus - ein root-Ordner blieb darum mit Sicherheitsstopp stehen. Gehört das Ziel root und ist PS5 Cleanup root,
     * ist es selbst der Besitzer: es gibt sich die eigenen Rechte (u+rwx) und öffnet nochmal. Nur in einem Programmordner, in dem auch der
     * Besitzer-Weg erlaubt wäre (besitzer_erlaubt: nie Sony-Bereich user/system_data). Der Ordner wird ohnehin gelöscht. */
    /* Prüfung 646: nie an einem Einhängepunkt (anderes Gerät als der Ordner darüber - ein eingehängter Ordner wird nie verändert, wie
     * Codex 601); scheitert der Weg, steht der Grund im Protokoll (B4); Rechte bei späterem Abbruch zurück über die Hülle (B3). */
    char rnote[150] = "";
    if (!direkt && fd < 0 && rechte_fehler(errno) && root_eigen(&st, name) && (st.st_mode & 0700) != 0700
        && pfad && besitzer_erlaubt(pfad) && !(g_dz && env(g_dz, "EIGENRECHTE_AUS"))) {
        int e0 = errno; struct stat ps; int ep = 0;
        /* Prüfung 647 B3: auch über die Einhängeliste (nullfs zeigt dieselbe Geräte-Nr.); nur ein BESTÄTIGTER Einhängepunkt sperrt - ist
         * die Liste nicht lesbar (-1), bleibt es beim Gerätevergleich, sonst fiele #1293 auf der PS5 womöglich ganz aus */
        if (g_dz) { arena *ea = arena_neu(); ep = ist_einhaengepunkt(g_dz, pfad, echt(g_dz, ea, pfad)); arena_frei(ea); }
        if (fstat(pfd, &ps) != 0 || ps.st_dev != st.st_dev || ep == 1) snprintf(rnote, sizeof rnote, " - als Besitzer (root) nicht versucht: Einhängepunkt");
        else if (fchmodat(pfd, name, (st.st_mode & 07777) | 0700, AT_SYMLINK_NOFOLLOW) != 0)
            snprintf(rnote, sizeof rnote, " - als Besitzer (root) Rechte setzen: %s", strerror(errno));
        else {
            *rg = true; *ralt = st.st_mode & 07777; *rst = st;
            fd = bschritt(B_OEFFNEN, pfd, name, 0, NULL);
            if (fd < 0) snprintf(rnote, sizeof rnote, " - als Besitzer (root) Rechte auf %03o gesetzt, danach öffnen: %s", (unsigned)((st.st_mode & 07777) | 0700), strerror(errno));
        }
        if (fd < 0) errno = e0;
    }
    if (!direkt && fd < 0) {   /* 1.5: voller Pfad; 1.5.1 (#843): dazu Besitzer und Rechte des Ziels - sonst bleibt die Ursache offen */
        schritt("Ziel öffnen %s: %s (Besitzer %u:%u, Rechte %03o)%s", pfad ? pfad : name, strerror(errno), (unsigned)st.st_uid, (unsigned)st.st_gid, (unsigned)(st.st_mode & 07777), rnote);
        return -1;
    }
    struct stat st2;
    int u = direkt ? EACCES : 0;
    if (direkt) schritt("Ziel %s ist ein fremder privater Ordner (Besitzer %u)", name, (unsigned)st.st_uid);
    else if (offen_ansehen(fd, name, &st2) != 0) {   /* PS5 08:19: unbrauchbar = fehlende Rechte -> gleich hier als Besitzer (privat_weg_x) */
        int e = errno; SCHRITT_FEHLER("Ziel geöffnet, Angaben nicht lesbar", name); close(fd);
        u = unbrauchbar(e);
    }
    else if ((st2.st_ino != st.st_ino || st2.st_dev != st.st_dev) && fremd_privat(&st, name)) {   /* PS5 12:25: privat, geöffnet mit anderen Angaben */
        schritt("Ziel geöffnet, aber anders als angesehen (privat): Gerät %lu/%lu, Knoten %lu/%lu", (unsigned long)st.st_dev, (unsigned long)st2.st_dev, (unsigned long)st.st_ino, (unsigned long)st2.st_ino);
        close(fd); u = EACCES;
    }
    if (u != 0) {
        if (u != EACCES || !pfad || !g_besitzer_frei || !g_dz) { errno = u == EACCES ? EAGAIN : u; return -1; }   /* ohne Pfad/Freigabe: Stopp wie bisher */
        /* Codex-Prüfung 184 (P1): mit dem Ziel (st) und dem Ordner darüber (pfd), wie eben gesehen - nicht über weg_antwort/privat_weg, das
         * beides nicht kennt (dort könnte inzwischen ein anderer Ordner unter dem Namen liegen). Scheitert es, nie nochmal ohne sie. */
        char zuerst[390]; snprintf(zuerst, sizeof zuerst, "%s", g_schritt); g_schritt[0] = 0;   /* 1.5: mehr Platz (Pfad, Rechte) */
        arena *pa = arena_neu();
        int r = privat_weg_x(g_dz, pa, pfad, 2, &st, pfd);
        int e2 = errno;
        arena_frei(pa);
        if (r != 0) {   /* NEU 1.7 (X2): Ziel übernehmen, prüfen, löschen - bleibt es stehen, Besitzer und Rechte zurück */
            char sg[390]; snprintf(sg, sizeof sg, "%s", g_schritt); g_schritt[0] = 0;
            arena *ua = arena_neu(); uebernahme_t uz;
            int fz = uebernehmen(pfd, name, &st, pfad, EACCES, &uz);
            int rz = -1;
            if (fz >= 0) {
                rz = baum_pruefen(fz, ua, 0, pfad); if (rz == 0) rz = baum_loeschen(fz, ua, 0, pfad);
                close(fz);
                if (rz == 0 && bschritt(B_WEG, pfd, name, AT_REMOVEDIR, NULL) != 0) { rz = -1; SCHRITT_FEHLER("Löschen: übernommenes Ziel entfernen", name); }
                if (rz != 0) zurueckgeben(pfd, name, &uz);
            }
            arena_frei(ua);
            if (rz == 0) { g_schritt[0] = 0; return 0; }
            if (!g_schritt[0]) snprintf(g_schritt, sizeof g_schritt, "%s", sg);
            else { char z2[380]; snprintf(z2, sizeof z2, "%s", g_schritt); snprintf(g_schritt, sizeof g_schritt, "%.200s; übernehmen: %.180s", sg, z2); }
            char dann[380]; snprintf(dann, sizeof dann, "%s", g_schritt[0] ? g_schritt : strerror(e2 ? e2 : EIO));
            snprintf(g_schritt, sizeof g_schritt, "%.385s; dann als Besitzer: %.375s", zuerst, dann);
            errno = (e2 == 0 || rechte_fehler(e2)) ? EAGAIN : e2;   /* kein zweiter Versuch in weg_antwort */
            return -1;
        }
        g_schritt[0] = 0;
        return 0;
    }
    if (st2.st_ino != st.st_ino || st2.st_dev != st.st_dev) {   /* inzwischen getauscht */
        schritt("Ziel geöffnet, aber anders als angesehen: Gerät %lu/%lu, Knoten %lu/%lu", (unsigned long)st.st_dev, (unsigned long)st2.st_dev, (unsigned long)st.st_ino, (unsigned long)st2.st_ino);
        close(fd); errno = EAGAIN; return -1; }
    int e = einbindung(pfd, fd);
    if (e != 0) { close(fd); if (e > 0) errno = EXDEV; SCHRITT_FEHLER("Ziel Einbindung", name); return -1; }
    arena *a = arena_neu();
    g_datei_n = 0; g_datei_e = 0; g_datei_wo[0] = 0;   /* NEU 2.1 (F-128) */
    g_unlesbar_ok = true; g_unlesbar_jetzt = false; g_unlesbar_n = 0; g_unlesbar_e = 0; g_unlesbar_wo[0] = 0; g_unlesbar_id_n = 0; g_weg_n = g_weg_ges = 0;   /* NEU 2.0 (#3005) */
    int r = baum_pruefen(fd, a, 0, pfad);
    if (r == 0) r = baum_loeschen(fd, a, 0, pfad);
    int s2 = errno; g_unlesbar_ok = false; arena_frei(a); close(fd); errno = s2;
    if (r) return -1;
    const bool selbst_unlesbar = g_unlesbar_jetzt; g_unlesbar_jetzt = false;
    if (g_unlesbar_n == 0 && bschritt(B_WEG, pfd, name, AT_REMOVEDIR, NULL) == 0) return 0;
    if (selbst_unlesbar) {   /* Prüfung 756: der gewählte Ordner selbst - nichts gelöscht, Inhalt unbekannt */
        g_schritt[0] = 0; schritt(PS5C_UNLESBAR_SELBST " %s", pfad ? pfad : name); errno = g_unlesbar_e; return -1; }
    if (g_datei_n > 0) {   /* NEU 2.1 (F-128): alles andere ist weg */
        g_schritt[0] = 0; schritt(PS5C_DATEI_REST " (gelöscht %d, übrig %d, Fehler %s): %s", g_weg_ges, g_unlesbar_n, strerror(g_datei_e), g_datei_wo);
        errno = g_datei_e; return -1;
    }
    if (g_unlesbar_n > 0) {   /* alles andere ist weg; Text für kern_loeschen.c */
        g_schritt[0] = 0; schritt(PS5C_UNLESBAR_REST " (gelöscht %d): %s", g_weg_ges, g_unlesbar_wo);
        errno = g_unlesbar_e ? g_unlesbar_e : EINVAL; return -1;
    }
    /* NEU 1.0.10 (PS5 13.11.2026 13:36, 16:44 und 16:55, /user/data/playden): direkt nach dem Leeren (Teile davon als Besitzer) lehnt die PS5
     * das Entfernen des leeren Ziels ab - OHNE Grund (errno 0, im Protokoll stand dafür "Input/output error"); in einem neuen Lauf geht es
     * sofort (15:07). Der bisherige Nachversuch sprang nur bei EIO an und nahm denselben, vor dem Wechsel geöffneten Ordner darüber.
     * Jetzt bis zu 5 Nachversuche (je 0,3 s) bei EIO, EBADF oder ohne Grund - mit NEU geöffnetem Ordner darüber (wie privat_weg_x beim
     * geleerten Ordner) und nur für genau denselben Ordner (Gerät, Knoten); inzwischen weg = erreicht (Codex 200). */
    int e1 = errno;
    if (e1 == EIO || e1 == EBADF || e1 == 0) {
        int e3 = e1; bool fremd = false;
        for (int nv = 0; nv < 5 && !fremd && !zugriff_rechte_kaputt; nv++) {
            usleep(300000);
            arena *ra = (pfad && g_dz) ? arena_neu() : NULL;
            const char *bl2 = NULL;
            int p2 = ra ? eltern_oeffnen(g_dz, ra, pfad, &bl2) : -1;
            int q = p2 >= 0 ? p2 : pfd; const char *qn = p2 >= 0 ? bl2 : name;
            struct stat st3; int r3 = -1;
            if (bschritt(B_STAT, q, qn, 0, &st3) != 0) { e3 = errno; if (e3 == ENOENT) r3 = 0; }
            else if (!S_ISDIR(st3.st_mode) || st3.st_ino != st.st_ino || st3.st_dev != st.st_dev) { e3 = EIO; fremd = true; }   /* etwas anderes unter dem Namen: nicht anfassen */
            else if (bschritt(B_WEG, q, qn, AT_REMOVEDIR, NULL) == 0) r3 = 0;
            else { e3 = errno; if (e3 == ENOENT) r3 = 0; }
            if (p2 >= 0) close(p2);
            if (ra) arena_frei(ra);
            if (r3 == 0) return 0;
        }
        schritt("Löschen: geleertes Ziel selbst entfernen %s: zuerst %s, nach den Nachversuchen %s", name, e1 ? strerror(e1) : "ohne Grund", e3 ? strerror(e3) : "ohne Grund");
        errno = e3 ? e3 : EIO;
        return -1;
    }
    errno = e1;
    SCHRITT_FEHLER("Löschen: geleertes Ziel selbst entfernen", name);   /* NEU 1.0.10 (PS5 13:36): bisher ohne Schritt-Angabe */
    return -1;
}
/* NEU 1.7 (Prüfung 646 B3): hat der root-Weg die Rechte des Ziels geöffnet und bleibt der Ordner danach doch stehen (Fehler, Einbindung,
 * Abbruch), werden die alten Rechte zurückgestellt - nur am selben Ordner (Gerät, Knoten), wie es der Besitzer-Weg seit 1.5 tut. */
static int baum_weg_at(int pfd, const char *name, const char *pfad)
{
    bool rg = false; mode_t ralt = 0; struct stat rst; memset(&rst, 0, sizeof rst);
    int r = baum_weg_at_kern(pfd, name, pfad, &rg, &ralt, &rst);
    if (r != 0 && rg) {   /* Prüfung 647 B4: nicht stumm - das Protokoll sagt, ob die Rechte zurückgestellt wurden */
        int se = errno; struct stat zs; size_t gl0 = strlen(g_schritt);
        if (fstatat(pfd, name, &zs, AT_SYMLINK_NOFOLLOW) != 0) {   /* ENOENT: Ordner ist weg, nichts zurückzustellen (Prüfung 648: sonst melden) */
            if (errno != ENOENT && gl0 + 1 < sizeof g_schritt) snprintf(g_schritt + gl0, sizeof g_schritt - gl0, " (Rechte NICHT zurückgestellt: Ordner nicht ansehbar, %s)", strerror(errno)); }
        else if (!S_ISDIR(zs.st_mode) || zs.st_dev != rst.st_dev || zs.st_ino != rst.st_ino) {
            if (gl0 + 1 < sizeof g_schritt) snprintf(g_schritt + gl0, sizeof g_schritt - gl0, " (Rechte NICHT zurückgestellt: unter dem Namen liegt inzwischen etwas anderes)"); }
        else if (fchmodat(pfd, name, ralt, AT_SYMLINK_NOFOLLOW) == 0) {
            if (gl0 + 1 < sizeof g_schritt) snprintf(g_schritt + gl0, sizeof g_schritt - gl0, " (Rechte wieder %03o)", (unsigned)ralt); }
        else if (gl0 + 1 < sizeof g_schritt) snprintf(g_schritt + gl0, sizeof g_schritt - gl0, " (Rechte NICHT zurückgestellt: %s)", strerror(errno));
        errno = se;
    }
    return r;
}
/* Pfadtext -> sicher löschen (für die Test-Nachbildung des ShadowMount) */
static int baum_weg(const char *r)
{
    char *k = strdup(r), *sl = strrchr(k, '/');
    if (!sl || sl == k) { free(k); errno = EINVAL; return -1; }
    *sl = 0;
    int pfd = open(k, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    int e = errno;
    if (pfd < 0) { free(k); errno = e; return -1; }
    ps5c_ordner_merken(pfd, k);
    int x = baum_weg_at(pfd, sl + 1, NULL);
    e = errno; close(pfd); free(k); errno = e;
    return x;
}
#endif

static antwort d_schreibe(zugriff *z, arena *a, const char *pfad, const void *daten, size_t n)
{
    dz *d = z->zustand;
    if (STIRBT(d, VERB(a, "STOR ", pfad))) return TOT;
#ifdef KERN_LOESCHEN
    if (zugriff_rechte_kaputt) return A(a, 550, "550 Rechte nicht zurueckgestellt - nichts veraendert");   /* NEU 1.0.9 */
    const char *v = norm(a, pfad);
    if (env(d, "STOPFAIL") && txt_endet(v, "/STOP")) return A(a, 550, "550 Permission denied");
    const char *bl; int pfd = eltern_oeffnen(d, a, v, &bl);              /* NEU 1.1 (S4) */
    if (pfd < 0) { int e = errno; return A(a, 550, VERB(a, "550 ", strerror(e), g_aufruf[0] ? VERB(a, " [Aufruf: ", g_aufruf, "]") : "")); }   /* 1.1.1: mit Aufruf */
    /* NEU 1.1 (Codex-Prüfung 26.10.2026): nicht beim Öffnen leeren (O_TRUNC) - erst prüfen, dass es eine
     * gewöhnliche Datei ohne weitere harte Verknüpfung ist. Sonst könnte über einen harten Link eine
     * geschützte Datei geleert werden. */
    int fd = openat(pfd, bl, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0666);
    int e = errno;
    if (fd < 0 && e == EEXIST) {
        /* Datei gibt es schon: NIE abschneiden oder überschreiben (könnte ein harter Link auf etwas Wichtiges sein).
         * Eine leere Meldedatei (STOP) ist dann schon da - das reicht. Alles andere: abgelehnt. */
        struct stat sst;
        bool ok = n == 0 && fstatat(pfd, bl, &sst, AT_SYMLINK_NOFOLLOW) == 0 && S_ISREG(sst.st_mode);
        close(pfd);
        return ok ? A(a, 226, "226 schon vorhanden - unveraendert") : A(a, 550, "550 vorhanden - nicht veraendert");
    }
    close(pfd);
    if (fd < 0) return A(a, 550, VERB(a, "550 ", strerror(e)));
    size_t gesch = 0; ssize_t k = 0;
    while (gesch < n && (k = write(fd, (const char *)daten + gesch, n - gesch)) > 0) gesch += (size_t)k;
    bool fs = gesch == n && fsync(fd) == 0;   /* NEU 1.9 (Prüfung 710 P2-2): erst auf der Platte, dann gilt die Datei (Inhaltsliste) */
    close(fd);
    if (gesch != n) return A(a, 550, "550 write error");
    if (!fs) return A(a, 550, "550 fsync error");
    return A(a, 226, "226 done");
#else
    (void)daten; (void)n;
    return A(a, 550, "550 nicht eingebaut");
#endif
}

/* NEU 1.0.6: Sonys Deinstallations-Dienst (siehe zugriff.h) */
antwort (*zugriff_sony_deinstallieren)(arena *a, const char *id, bool nur_pruefen) = NULL;
antwort (*zugriff_kachel_db)(arena *a, const char *id, bool nur_pruefen) = NULL;
antwort (*zugriff_zusatz)(arena *a, const char *arg, bool nur_pruefen) = NULL;   /* NEU 1.0.10 (22:40) */
antwort (*zugriff_update)(arena *a, const char *pfad, bool nur_pruefen) = NULL;   /* NEU 1.1 (zugriff.h) */
antwort (*zugriff_eingetragen)(arena *a, const char *id) = NULL;                     /* NEU 1.1 (Codex-Prüfung 328, zugriff.h) */
static bool kennung_gueltig(const char *id);
/* "<Kennung>" oder "<Kennung>/<Name>" (Name: 1-32 Zeichen A-Z a-z 0-9 _ -) */
static bool zusatz_arg_ok(const char *p)
{
    if (!p || strlen(p) < 9) return false;
    char id[10]; memcpy(id, p, 9); id[9] = 0;
    if (!kennung_gueltig(id)) return false;
    if (p[9] == 0) return true;
    if (p[9] != '/' || !p[10] || strlen(p + 10) > 32) return false;
    for (const char *q = p + 10; *q; q++) if (!((*q >= 'A' && *q <= 'Z') || (*q >= 'a' && *q <= 'z') || (*q >= '0' && *q <= '9') || *q == '_' || *q == '-')) return false;
    return true;
}
/* Test am PC (ZUSATZ=ok|keins|ablehnen): wie Sony - "ok" entfernt den Ordner des Zusatzinhalts (bzw. aller des Spiels) samt Infos */
static antwort zusatz_test(dz *d, arena *a, const char *t, const char *arg, bool nur_pruefen)
{
    if (!strcmp(t, "keins")) return A(a, 226, "226 Sony führt keinen Zusatzinhalt dazu");
    if (nur_pruefen) return A(a, 200, "200 Sony führt 1 Zusatzinhalt");
    if (!strcmp(t, "ablehnen")) return A(a, 550, "550 Sony hat den Zusatzinhalt nicht ausgetragen (0x80990001)");
    if (!strcmp(t, "teil")) return AA(a, 551, "551 Sony hat angenommen, 1 von 2 Zusatzinhalt(en) stehen nach 30 s aber noch in Sonys Liste", ANTW_ANGENOMMEN);
#ifdef KERN_LOESCHEN
    char id[10]; memcpy(id, arg, 9); id[9] = 0;
    const char *rest = arg[9] ? arg + 9 : "";
    baum_weg(echt(d, a, VERB(a, "/user/addcont/", id, rest)));
    baum_weg(echt(d, a, VERB(a, "/user/appmeta/addcont/", id, rest)));
#else
    (void)d; (void)arg;
#endif
    return A(a, 200, "200 ausgetragen: 1");
}   /* NEU 1.0.10 (zugriff.h) */
static bool kennung_gueltig(const char *id)
{
    if (!id || strlen(id) != 9) return false;
    for (int i = 0; i < 9; i++) if (i < 4 ? !(id[i] >= 'A' && id[i] <= 'Z') : !(id[i] >= '0' && id[i] <= '9')) return false;
    return true;
}
/* NEU 1.1: <Speicher>/user/patch/<Kennung> (intern, /mnt/extN) */
static bool update_arg_ok(const char *p)
{
    if (!p) return false;
    const char *r = p;
    if (!strncmp(r, "/mnt/ext", 8) && r[8] >= '0' && r[8] <= '9') r += 9;
    return !strncmp(r, "/user/patch/", 12) && kennung_gueltig(r + 12);
}
/* NEU 1.1 (zugriff.h "SITE UPDATE"): Test am PC - ok: Sony entfernt das Update samt Ordner; keins: Spiel bei Sony nicht installiert;
 * ablehnen: Sony lehnt ab; langsam: angenommen, Ordner nach 5 Minuten noch da */
static antwort update_test(dz *d, arena *a, const char *t, const char *pfad, bool nur_pruefen)
{
    if (!strcmp(t, "keins")) return A(a, 226, "226 das Spiel ist bei Sony nicht installiert - das Update ist nur noch ein Rest");
    if (nur_pruefen) return A(a, 200, "200 über Sony entfernbar");
    if (!strcmp(t, "ablehnen")) return A(a, 550, "550 Sony hat das Update nicht entfernt (0x80990001)");
    if (!strcmp(t, "langsam")) return AA(a, 551, "551 Sony hat angenommen, der Update-Ordner ist nach 5 Minuten aber noch da", ANTW_ANGENOMMEN);
#ifdef KERN_LOESCHEN
    baum_weg(echt(d, a, norm(a, pfad)));
#else
    (void)d; (void)pfad;
#endif
    return A(a, 200, "200 Update über Sony entfernt");
}
int (*zugriff_einbindung)(arena *a, const char *id, const char **fstyp, const char **quelle) = NULL;   /* NEU 1.0.7 */
int (*zugriff_startordner_entfernen)(arena *a, bool nur_pruefen, const char **text) = NULL;   /* NEU 1.0.6 */
int (*zugriff_selbst_uebergeben)(arena *a, bool kachel, bool startordner, bool m2_bleibt, const char **text) = NULL;   /* NEU 1.0.6 */
int (*zugriff_system_ex_oeffnen)(arena *a, const char **text) = NULL;   /* NEU 1.0.7 */
void (*zugriff_diagnose)(const char *text) = NULL;   /* NEU 1.0.6 */
antwort (*zugriff_medium_loeschen)(arena *a, const char *pfad, bool nur_pruefen) = NULL;          /* NEU 1.0.7 */
antwort (*zugriff_spielstand_austragen)(arena *a, const char *ordner, bool nur_pruefen) = NULL;   /* NEU 1.0.7 */
antwort (*zugriff_ps4tr_pruefen)(arena *a, const char *ordner) = NULL;                             /* NEU 2.1 (F-116, zugriff.h) */
antwort (*zugriff_ps4tr_eintrag)(arena *a, const char *ordner) = NULL;
antwort (*zugriff_ps4tr_abgleich)(arena *a, const char *konto, const char *modus, const char *liste) = NULL;
antwort (*zugriff_ps4tr_lage)(arena *a, const char *konto) = NULL;
antwort (*zugriff_ps4tr_frei)(arena *a, const char *konto) = NULL;                                 /* NEU 1.9 (Prüfung 699) */
bool zugriff_ps4tr_pfad(const char *p, char konto[9], char npwr[13])
{
    static const char vorn[] = "/user/home/", mitte[] = "/trophy/data/";
    if (!p || strncmp(p, vorn, sizeof vorn - 1) != 0) return false;
    const char *u = p + sizeof vorn - 1;
    for (int i = 0; i < 8; i++) if (!((u[i] >= '0' && u[i] <= '9') || (u[i] >= 'a' && u[i] <= 'f') || (u[i] >= 'A' && u[i] <= 'F'))) return false;
    if (strncmp(u + 8, mitte, sizeof mitte - 1) != 0) return false;
    const char *n = u + 8 + sizeof mitte - 1;
    if (strlen(n) != 12 || strncmp(n, "NPWR", 4) != 0 || n[9] != '_') return false;
    for (int i = 4; i < 12; i++) if (i != 9 && !(n[i] >= '0' && n[i] <= '9')) return false;
    if (konto) { memcpy(konto, u, 8); konto[8] = 0; }
    if (npwr) { memcpy(npwr, n, 12); npwr[12] = 0; }
    return true;
}
static const char *kennung_aus(arena *a, const char *p) { const char *s = strrchr(p, '/'); return a_kopie(a, s ? s + 1 : p); }
static antwort d_sony(dz *d, arena *a, const char *befehl, const char *pfad)
{
    bool pruefen = strcmp(befehl, BEF_UNINSTALL_FRAGE) == 0;
    if (!pruefen && strcmp(befehl, BEF_UNINSTALL) != 0) return A(a, 502, "502 no");
    const char *t = env(d, "UNINSTALL");                          /* Test am PC */
    if (t) {
        if (pfad == NULL) return A(a, 200, "200 OK");
        const char *id = kennung_aus(a, pfad), *nie = env(d, "UNINSTALL_NIE");
        if (nie && strcmp(nie, id) == 0) return A(a, 550, "550 PS5 Cleanup läuft gerade über diese App");
        if (pruefen) return A(a, 200, "200 OK");
        {   /* NEU 1.0.7: Sony führt die Kennung nicht und app.db kennt sie nicht - Reste ohne Kachel (UNINSTALL_FEHLT: Liste mit Komma) */
            const char *fe = env(d, "UNINSTALL_FEHLT");
            if (strcmp(t, "fehlt") == 0 || (fe && strstr(VERB(a, ",", fe, ","), VERB(a, ",", id, ","))))
                return A(a, 226, "226 nicht im PS5-Menü eingetragen und nicht in app.db - Reste ohne Kachel");
        }
        if (strcmp(t, "ablehnen") == 0) return A(a, 553, "553 Sony 0x80990001");   /* 553: erster Auftrag ausdrücklich abgelehnt (zugriff.h) */
        /* NEU 1.0.10 (Codex-Prüfung 171, 1): Sony hat angenommen, die Kachel bleibt aber eingetragen (wie plattform_ps5.c nach 5 Minuten) */
        if (strcmp(t, "angenommen") == 0) return AA(a, 550, "550 Sony hat angenommen, die Kachel ist nach 5 Minuten aber noch eingetragen", ANTW_ANGENOMMEN);
        /* NEU 1.1 (Schritt 5): wie plattform_ps5.c sony_deinstallieren - vor der Ablehnung wurde schon etwas verändert (Einbindung gelöst) */
        if (strcmp(t, "veraendert") == 0) return AA(a, 553, "553 Sony 0x80990001 - bereits geändert: die Verknüpfung der Kachel im Systemordner wurde gelöst", ANTW_VERAENDERT);
        /* Codex-Prüfung 307: Gegenproben - Merkmal OHNE das Schlüsselwort im Text bzw. Schlüsselwörter OHNE Merkmal. So fällt auf, wenn
         * der Kern wieder den Text statt des Merkmals auswertet. */
        if (strcmp(t, "angenommen_merkmal") == 0) return AA(a, 550, "550 Sony 0x80990001 (Test: Merkmal ohne Schlüsselwort)", ANTW_ANGENOMMEN);
        if (strcmp(t, "veraendert_merkmal") == 0) return AA(a, 553, "553 Sony 0x80990001 (Test: Merkmal ohne Schlüsselwort)", ANTW_VERAENDERT);
        if (strcmp(t, "nur_wort") == 0) return A(a, 550, "550 Test: angenommen, bereits geändert: nur die Wörter, kein Merkmal");
#ifdef KERN_LOESCHEN
        if (strcmp(t, "halb") == 0) {                             /* NEU 1.0.10 (PS5-Löschtest 12.11.2026, TabShifter): Ordner weg, Kachel bleibt, Ablehnung */
            baum_weg(echt(d, a, norm(a, pfad)));
            baum_weg(echt(d, a, VERB(a, "/user/appmeta/", id)));
            baum_weg(echt(d, a, VERB(a, "/system_data/priv/appmeta/", id)));
            return A(a, 553, "553 Sony 0x80F50005");
        }
#endif
#ifdef KERN_LOESCHEN
        if (strcmp(t, "ok") == 0) {                               /* wie Sony: App-Ordner und Kachel-Infos weg */
            baum_weg(echt(d, a, norm(a, pfad)));
            baum_weg(echt(d, a, VERB(a, "/user/appmeta/", id)));
            baum_weg(echt(d, a, VERB(a, "/system_data/priv/appmeta/", id)));
        }
#endif
        return A(a, 200, "200 OK");                               /* "langsam": angenommen, aber es passiert nichts */
    }
    if (zugriff_sony_deinstallieren == NULL) return A(a, 502, "502 no");
    if (pfad == NULL) return A(a, 200, "200 OK");
    return zugriff_sony_deinstallieren(a, kennung_aus(a, pfad), pruefen);
}

/* NEU 1.0.7 (da_Chris86 01.11.2026): Bilder/Videos über Sonys Löschdienst, Spielstände samt Eintrag in der Spielstand-Liste
 * (siehe zugriff.h). Die Pfad-Regeln gelten für Kern, Simulation und PS5-Oberfläche gleich. */
static bool teil_ok(const char *s, size_t l) { return l > 0 && !(l == 1 && s[0] == '.') && !(l == 2 && s[0] == '.' && s[1] == '.'); }
static bool endet_ci(const char *s, const char *e)
{
    size_t n = strlen(s), m = strlen(e);
    if (n < m) return false;
    for (size_t i = 0; i < m; i++) { char c = s[n - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if (c != e[i]) return false; }
    return true;
}
bool zugriff_medium_pfad(const char *p)
{
    static const char *const W[2] = { "/user/av_contents/photo/", "/user/av_contents/video/" };
    if (!p) return false;
    const char *r = NULL;
    for (int i = 0; i < 2; i++) if (strncmp(p, W[i], strlen(W[i])) == 0) r = p + strlen(W[i]);
    if (!r) return false;
    int teile = 0; const char *letzt = r;
    for (const char *s = r;;) {
        const char *e = strchr(s, '/'); size_t l = e ? (size_t)(e - s) : strlen(s);
        if (!teil_ok(s, l)) return false;
        teile++; letzt = s;
        if (!e) break;
        s = e + 1;
    }
    /* NEU 1.3 (Rückmeldung #53, 19.11.2026): .ext ist wie .meta/.dat eine Begleitdatei (bei PS4-Spielen: Verknüpfung zur Trophäe) und keine
     * Aufnahme - Sony lehnte sie ab (0x809D5005), danach blieben die echten Videos stehen */
    return teile >= 3 && teile <= 4 && !endet_ci(letzt, ".meta") && !endet_ci(letzt, ".dat") && !endet_ci(letzt, ".ext");
}
bool zugriff_spielstand_pfad(const char *p, char *benutzer, bool *prospero, char *titel)
{
    if (!p || strncmp(p, "/user/home/", 11) != 0) return false;
    const char *b = p + 11;
    for (int i = 0; i < 8; i++) if (!((b[i] >= '0' && b[i] <= '9') || (b[i] >= 'a' && b[i] <= 'f') || (b[i] >= 'A' && b[i] <= 'F'))) return false;
    if (b[8] != '/') return false;
    const char *s = b + 9; bool pr;
    if (strncmp(s, "savedata_prospero/", 18) == 0) { pr = true; s += 18; }
    else if (strncmp(s, "savedata/", 9) == 0) { pr = false; s += 9; }
    else return false;
    size_t l = strlen(s);
    if (l == 0 || l > 64 || strchr(s, '/') || !teil_ok(s, l)) return false;
    for (size_t i = 0; i < l; i++) { char c = s[i]; if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c == '.')) return false; }
    if (benutzer) { memcpy(benutzer, b, 8); benutzer[8] = 0; }
    if (prospero) *prospero = pr;
    if (titel) { memcpy(titel, s, l); titel[l] = 0; }
    return true;
}
/* F-147: siehe zugriff.h */
void zugriff_medium_ausklingen(const char *pfad, const char *vorschau, int ms)
{
    const char *b = strrchr(pfad, '/'); if (!b) return;
    const char *pk = strrchr(b, '.'); const size_t sl = pk && pk > b + 1 ? (size_t)(pk - b - 1) : strlen(b + 1);
    char ordner[1100], bild[2][1100]; struct stat st;
    snprintf(ordner, sizeof ordner, "%.*s", (int)(b - pfad), pfad); snprintf(bild[0], sizeof bild[0], "%s.jpeg", vorschau); snprintf(bild[1], sizeof bild[1], "%s.jxr", vorschau);
    for (int t = 0; ; t += 10) {
        bool eigene = false, andere = false; DIR *d = opendir(ordner); const bool da = d != NULL;
        for (struct dirent *e; d && (e = readdir(d)) != NULL; ) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            if (!strncmp(e->d_name, b + 1, sl) && e->d_name[sl] == '.') eigene = true; else andere = true;
        }
        if (d) closedir(d);
        const bool vb = lstat(bild[0], &st) == 0 || lstat(bild[1], &st) == 0;
        if ((!vb && (!da || (!eigene && andere))) || t >= ms) return;
        usleep(10000);
    }
}
#ifdef KERN_LOESCHEN
/* Nachbau am PC: was Sonys Dienst nach seiner Antwort noch wegräumt (.ext, leere Ordner bis zum Spiel) */
typedef struct { char ext[1100]; int us; } medium_nach_t;
static void *medium_nach_faden(void *x)
{
    medium_nach_t *m = x; usleep((useconds_t)m->us); unlink(m->ext);
    for (int i = 0; i < 2; i++) { char *q = strrchr(m->ext, '/'); if (!q) break; *q = 0; usleep(200); if (rmdir(m->ext) != 0) break; }
    free(m); return NULL;
}
static void medium_nach(const char *ext, int hoechstens_us)
{
    static unsigned z = 7; z = z * 1103515245u + 12345u; medium_nach_t *m = calloc(1, sizeof *m); pthread_t th; if (!m) return;
    snprintf(m->ext, sizeof m->ext, "%s", ext); m->us = hoechstens_us > 0 ? (int)((z >> 8) % (unsigned)hoechstens_us) : 0;
    if (pthread_create(&th, NULL, medium_nach_faden, m) == 0) pthread_detach(th); else free(m);
}
#endif
static antwort d_medien(dz *d, arena *a, const char *befehl, const char *pfad)
{
    bool pruefen = strcmp(befehl, BEF_MEDIUM_FRAGE) == 0;
    if (!pruefen && strcmp(befehl, BEF_MEDIUM) != 0) return A(a, 502, "502 no");
    const char *v = pfad ? norm(a, pfad) : NULL;
    const char *t = env(d, "MEDIEN");                                 /* Test am PC */
    if (t) {
        if (v == NULL) return A(a, 200, "200 OK");
        if (!zugriff_medium_pfad(v)) return A(a, 550, "550 keine Aufnahme der Mediengalerie");
        if (pruefen) return A(a, 200, "200 OK");
        const char *nie = env(d, "MEDIEN_NIE"), *bl = strrchr(v, '/') + 1;
        if (strcmp(t, "ablehnen") == 0 || (nie && strcmp(nie, bl) == 0)) return A(a, 550, "550 Sony hat abgelehnt (0x809D5001)");
        if (strcmp(t, "langsam") == 0) return AA(a, 551, "551 Sony hat angenommen, nach 30 s ist die Aufnahme aber noch nicht ganz weg", ANTW_ANGENOMMEN);
        { const char *la = env(d, "MEDIEN_LANGSAM"); if (la && strcmp(la, bl) == 0) return AA(a, 551, "551 Sony hat angenommen, nach 30 s ist die Aufnahme aber noch nicht ganz weg", ANTW_ANGENOMMEN); }   /* NEU 1.5 (#796) */
#ifdef KERN_LOESCHEN
        if (strcmp(t, "ok") == 0) {                                   /* wie Sony: Aufnahme, .meta/.dat, Vorschaubild, leere Ordner */
            { const char *ms = env(d, "MEDIEN_MS"); if (ms) usleep((useconds_t)atoi(ms) * 1000u); }   /* F-143: so lange wie Sonys Dienst (test_viele_bilder.py) */
            const char *pk = strrchr(bl, '.');
            const char *stamm = pk && pk > bl ? a_kopie_n(a, v, (size_t)(pk - v)) : v;
            const char *weg[4] = { v, VERB(a, stamm, ".meta"), VERB(a, stamm, ".dat"), VERB(a, "/user/av_contents/thumbnails/", v + 18, ".jxr") };
            for (int i = 0; i < 4; i++) unlink(echt(d, a, weg[i]));
            {   /* F-147: wie Sony - .ext und der Ordner gehen erst nach der Antwort (MEDIEN_NACH_US: höchstens so viele Mikrosekunden später) */
                const char *na = env(d, "MEDIEN_NACH_US"), *ext = echt(d, a, VERB(a, stamm, ".ext"));
                if (na) { const char *jp = echt(d, a, VERB(a, "/user/av_contents/thumbnails/", v + 18, ".jpeg")); unlink(jp); rmdir(a_kopie_n(a, jp, (size_t)(strrchr(jp, '/') - jp))); medium_nach(ext, atoi(na)); if (!env(d, "MEDIEN_OHNE_PUFFER")) zugriff_medium_ausklingen(echt(d, a, v), echt(d, a, VERB(a, "/user/av_contents/thumbnails/", v + 18)), 400); return A(a, 200, "200 OK"); }
            }
            for (int i = 0; i < 4; i += 3) {                          /* leere Ordner bis einschließlich Spiel-Ordner */
                const char *o = weg[i];
                int mind = i == 3 ? 6 : 5;                            /* /user/av_contents/[thumbnails/]<art>/<App>/<Spiel> */
                for (;;) {
                    int x = txt_letzter(o, '/'); if (x <= 0) break;
                    o = a_kopie_n(a, o, (size_t)x);
                    int st = 0; for (const char *q = o; *q; q++) if (*q == '/') st++;
                    if (st < mind || rmdir(echt(d, a, o)) != 0) break;
                }
            }
        }
#endif
        return A(a, 200, "200 OK");
    }
    if (zugriff_medium_loeschen == NULL) return A(a, 502, "502 no");
    return zugriff_medium_loeschen(a, v, v ? pruefen : true);
}
static bool konto_nummer(const char *k) { return k && strlen(k) == 8 && strspn(k, "0123456789abcdef") == 8; }
static bool npwr_liste(const char *l)   /* "NPWR05254_00,NPWR09396_00" */
{
    for (;;) {
        if (strncmp(l, "NPWR", 4) != 0 || strspn(l + 4, "0123456789") != 5 || l[9] != '_' || strspn(l + 10, "0123456789") != 2) return false;
        if (!l[12]) return true;
        if (l[12] != ',') return false;
        l += 13;
    }
}
static antwort d_ps4tr(dz *d, arena *a, const char *befehl, const char *pfad)   /* NEU 1.9 (zugriff.h) */
{
    if (strcmp(befehl, BEF_PS4TR_FREI_FRAGE) == 0) {   /* NEU 1.9 (Prüfung 699 P1): Trophäen gerade geöffnet? */
        if (!pfad || strlen(pfad) != 8) return A(a, 550, "550 no");
        const char *e = env(d, "PS4TR");                              /* Test am PC */
        if (e && strcmp(e, "unklar") == 0) return A(a, 550, "550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert");
        if (e) { antwort r = strcmp(e, "belegt") == 0 ? A(a, 550, "550 die Trophäen sind gerade geöffnet - erst das Trophäen-Menü bzw. das Spiel schließen") : A(a, 200, "200 frei"); if (r.code == 550) r.art = ANTW_SPIEL_OFFEN; return r; }
        if (zugriff_ps4tr_frei == NULL) return A(a, 200, "200 frei");   /* am PC gibt es keine geöffneten Trophäen */
        return zugriff_ps4tr_frei(a, pfad);
    }
    if (strcmp(befehl, BEF_PS4TR_LAGE_FRAGE) == 0) {   /* NEU 2.1 (F-116): passt Sonys Liste zu den Trophäen? */
        if (!konto_nummer(pfad)) return A(a, 550, "550 no");
        const char *e = env(d, "PS4TR_LAGE");                         /* Test am PC */
        if (e) { char *x = a_kopie(a, e); for (char *c = x; *c; c++) if (*c == ',') *c = ' '; return A(a, 200, a_fmt(a, "200 %s", x)); }
        if (env(d, "PS4TR")) return A(a, 200, "200 0 0 0");
        if (zugriff_ps4tr_lage == NULL) return A(a, 502, "502 no");
        return zugriff_ps4tr_lage(a, pfad);
    }
    if (strcmp(befehl, BEF_PS4TR_ABGLEICH) == 0) {   /* NEU 2.1 (F-116): die eine Stelle, an der Sonys Liste geändert wird */
        const char *t1 = pfad ? strchr(pfad, ' ') : NULL, *t2 = t1 ? strchr(t1 + 1, ' ') : NULL;
        if (!t1 || !t2 || !t2[1]) return A(a, 550, "550 no");
        const char *konto = a_kopie_n(a, pfad, (size_t)(t1 - pfad)), *modus = a_kopie_n(a, t1 + 1, (size_t)(t2 - t1 - 1)), *l = t2 + 1;
        const bool alles = strcmp(modus, "alles") == 0;
        if (!konto_nummer(konto) || (!alles && strcmp(modus, "weg") != 0 && strcmp(modus, "stand") != 0) || (alles ? strcmp(l, "-") != 0 : !npwr_liste(l))) return A(a, 550, "550 no");
        const char *e = env(d, "PS4TR");                              /* Test am PC: nur so tun, als ob - eine fehlende Liste entsteht */
        if (e) {
            if (strcmp(e, "belegt") == 0) return AA(a, 550, "550 die Trophäen sind gerade geöffnet - erst das Trophäen-Menü bzw. das Spiel schließen", ANTW_REGEL);
            if (strcmp(e, "regel") == 0) return AA(a, 550, "550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", ANTW_REGEL);
            if (strcmp(e, "ablehnen") == 0) return AA(a, 550, "550 Aufbau der Spiele-Liste unbekannt - nichts geändert", ANTW_ANDERS);   /* Merkmale wie in app/plattform_ps5.c */
            if (strcmp(e, "fehler") == 0) return A(a, 550, "550 geänderte Liste ließ sich nicht sicher schreiben - nichts geändert");
#ifndef KERN_LOESCHEN
            return A(a, 550, "550 nicht eingebaut");   /* die Oberfläche löscht und schreibt nie selbst */
#else
            const char *z = VERB(a, "/user/home/", konto, "/trophy/data/sce_trop");
            if (strcmp(modus, "weg") != 0 && !da(echt(d, a, VERB(a, z, "/trophy.img")))) {
                static const char *const n3[3] = { "/trpsummary.dat", "/sealedkey", "/trophy.img" };
                mkdir(echt(d, a, z), 0770);
                for (int i = 0; i < 3; i++) { FILE *fz = fopen(echt(d, a, VERB(a, z, n3[i])), "wb"); if (fz) { fputs("LISTE NEU", fz); fclose(fz); } }
            }
            int k = 1; for (const char *c = l; *c; c++) if (*c == ',') k++;
            return A(a, 200, a_fmt(a, "200 %d 0", k));
#endif
        }
        if (zugriff_ps4tr_abgleich == NULL) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
        return zugriff_ps4tr_abgleich(a, konto, modus, l);
    }
    const char *v = pfad ? norm(a, pfad) : NULL, *t = env(d, "PS4TR");   /* Test am PC */
    if (strcmp(befehl, BEF_PS4TR_EINTRAG_FRAGE) == 0) {   /* NEU 1.9: Sichern, Vergleichen */
        if (!v) return A(a, 550, "550 no");
        if (!zugriff_ps4tr_pfad(v, NULL, NULL)) return A(a, 550, "550 kein Trophäen-Fortschritt eines PS4-Spiels");
        if (t) {
            if (strcmp(t, "belegt") == 0) return A(a, 550, "550 die Trophäen sind gerade geöffnet - erst das Trophäen-Menü bzw. das Spiel schließen");
            if (strcmp(t, "unlesbar") == 0) return A(a, 550, "550 Liste der PS4-Spiele nicht lesbar");
            const char *h = env(d, "PS4TR_EINTRAG"); return A(a, 200, a_fmt(a, "200 %s", h ? h : "-"));
        }
        if (zugriff_ps4tr_eintrag == NULL) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
        return zugriff_ps4tr_eintrag(a, v);
    }
    if (strcmp(befehl, BEF_PS4TR_FRAGE) != 0) return A(a, 502, "502 no");
    if (t) {
        if (v == NULL) return A(a, 200, "200 OK");
        if (!zugriff_ps4tr_pfad(v, NULL, NULL)) return A(a, 550, "550 kein Trophäen-Fortschritt eines PS4-Spiels");
        if (strcmp(t, "belegt") == 0) return AA(a, 550, "550 die Trophäen sind gerade geöffnet - erst das Trophäen-Menü bzw. das Spiel schließen", ANTW_REGEL);
        return A(a, 200, "200 OK");
    }
    if (zugriff_ps4tr_pruefen == NULL) return A(a, 502, "502 no");
    return zugriff_ps4tr_pruefen(a, v);
}
static antwort d_spielstand(dz *d, arena *a, const char *befehl, const char *pfad)
{
    bool pruefen = strcmp(befehl, BEF_SPIELSTAND_FRAGE) == 0;
    if (!pruefen && strcmp(befehl, BEF_SPIELSTAND) != 0) return A(a, 502, "502 no");
    const char *v = pfad ? norm(a, pfad) : NULL;
    const char *t = env(d, "SPIELSTAND");                             /* Test am PC */
    if (t) {
        if (v == NULL) return A(a, 200, "200 OK");
        if (!zugriff_spielstand_pfad(v, NULL, NULL, NULL)) return A(a, 550, "550 kein Spielstand-Ordner");
        if (strcmp(t, "belegt") == 0) { antwort r = A(a, 550, "550 der Spielstand ist gerade in Benutzung (Spiel läuft) - erst das Spiel schließen"); r.art = ANTW_SPIEL_OFFEN; return r; }   /* 1.9 (#2018) */
        if (pruefen) return A(a, 200, "200 OK");
        if (strcmp(t, "ablehnen") == 0) return A(a, 550, "550 Spielstand-Liste ist gerade belegt - nichts geändert");
        return A(a, 200, "200 2 Einträge ausgetragen");
    }
    if (zugriff_spielstand_austragen == NULL) return A(a, 502, "502 no");
    return zugriff_spielstand_austragen(a, v, v ? pruefen : true);
}

void (*zugriff_wegdiagnose)(void (*zeile)(void *c, const char *t), void *c) = NULL;   /* NEU 1.1.1, siehe zugriff.h */

/* ---------------------------------------------------------------- Playden (NEU 1.0.10, siehe zugriff.h) */
int (*zugriff_playden)(arena *a, bool beenden, const char **text) = NULL;
int (*zugriff_titel_offen)(const char *liste, char *aus, size_t max) = NULL;   /* NEU 2.0 (28.12.2026) */
int (*zugriff_titel_laeuft)(const char *id) = NULL;
int (*zugriff_port_belegt)(int port) = NULL;
int (*zugriff_prog_laeuft)(const char *name) = NULL;   /* NEU 1.4 (zugriff.h) */
int (*zugriff_quelle_eingebunden)(arena *a, const char *pfad, const char **wo) = NULL;   /* NEU 1.4 (zugriff.h, Rückmeldungen #260/#276) */
static size_t einb_norm(char *aus, size_t max, const char *p)   /* /data/... -> /user/data/..., ohne Schrägstrich am Ende; 0 = leer oder zu lang */
{
    if (!p || p[0] != '/') { aus[0] = 0; return 0; }
    int w = (!strncmp(p, "/data/", 6) || !strcmp(p, "/data")) ? snprintf(aus, max, "/user%s", p) : snprintf(aus, max, "%s", p);
    if (w < 0 || (size_t)w >= max) { aus[0] = 0; return 0; }
    size_t l = (size_t)w;
    while (l > 1 && aus[l - 1] == '/') aus[--l] = 0;
    return l;
}
static bool einb_unter(const char *x, size_t xl, const char *p, size_t pl) { return pl > 1 && xl >= pl && !strncmp(x, p, pl) && (x[pl] == '/' || x[pl] == 0); }
int zugriff_einbindung_trifft(const char *von, const char *nach, const char *pfad)
{
    char p[1100], v[1100], n[1100];
    size_t pl = einb_norm(p, sizeof p, pfad);
    if (!pl) return -1;
    size_t vl = einb_norm(v, sizeof v, von), nl = einb_norm(n, sizeof n, nach);
    if ((von && von[0] == '/' && !vl) || (nach && nach[0] == '/' && !nl)) return -1;   /* zu lang zum Vergleichen - lieber "betroffen" */
    if (vl && einb_unter(v, vl, p, pl)) return 1;   /* Quelle liegt in pfad */
    if (nl && einb_unter(n, nl, p, pl)) return 1;   /* Einhängepunkt liegt in pfad */
    /* Codex-Prüfung 561 (1): pfad liegt in einer eingebundenen Quelle - nur unterhalb eines Programmordners, nicht /user/data als Ganzes */
    if (vl > 11 && !strncmp(v, "/user/data/", 11) && einb_unter(p, pl, v, vl)) return 1;
    /* NEU 2.1 (Prüfung 818 P3-3): ebenso auf M.2, USB-Laufwerk und erweitertem Speicher - erst ab dem Ordner eines Spiels (/mnt/ext1/homebrew/<Spiel>), nie ein ganzes Laufwerk oder sein homebrew */
    int st = 0; for (size_t i = 0; i < vl; i++) if (v[i] == '/') st++;
    if (st >= 4 && !strncmp(v, "/mnt/", 5) && einb_unter(p, pl, v, vl)) return 1;
    return 0;
}
/* "SITE LAEUFT?" Kennung: 200 = das Spiel läuft (seine Sandbox ist eingehängt), 250 = nein, 502 = nicht feststellbar bzw. gibt es nicht.
 * "SITE PS4MOUNT?": 200 = ps4mount läuft (hält 127.0.0.1:9032 - gasb07/ps4mount src/main.c LOCK_PORT), 250 = nein, 502 = nicht feststellbar */
static antwort d_frage(dz *d, arena *a, const char *befehl, const char *pfad)
{
    if (!strcmp(befehl, BEF_LAEUFT_FRAGE)) {
        const char *t = env(d, "LAEUFT");
        if (t) return pfad && liste_hat(t, pfad) ? A(a, 200, "200 läuft") : A(a, 250, "250 läuft nicht");
        if (!zugriff_titel_laeuft || !pfad) return A(a, 502, "502 no");
        int r = zugriff_titel_laeuft(pfad);
        return r == 1 ? A(a, 200, "200 läuft") : r == 0 ? A(a, 250, "250 läuft nicht") : A(a, 502, "502 nicht feststellbar");
    }
    const char *t = env(d, "PS4MOUNT");
    if (t) return !strcmp(t, "laeuft") ? A(a, 200, "200 läuft") : A(a, 250, "250 läuft nicht");
    if (!zugriff_port_belegt) return A(a, 502, "502 no");
    int r = zugriff_port_belegt(9032);
    return r == 1 ? A(a, 200, "200 läuft") : r == 0 ? A(a, 250, "250 läuft nicht") : A(a, 502, "502 nicht feststellbar");
}
/* NEU 2.1 (F-131, #3366): der Schlüssel eines Spiels in Playdens Spieleliste. Steam: die App-Nummer. Andere Läden (leolobato/playden-ps5, Stand 1.1.2027, library/store.cpp
 * ToKey und runtime/game_install.cpp WriteRecord): "store" und "game" im Eintrag, der Schlüssel ist "<store>-<game>". Bis 2.0 blieben diese Spiele stehen, obwohl Playden sie
 * genauso austrägt wie Steam-Spiele. NULL = ein Laden, den wir nicht kennen, oder ein unerwarteter Aufbau */
bool zugriff_playden_schluessel_gut(const char *s)
{
    size_t n = strlen(s), z = strspn(s, "0123456789");
    if (z == n) return n > 0 && n <= 10 && s[0] != '0';
    static const char *const LADEN[] = { "gog-", "epic-", "ea-", "local-", NULL };
    for (int i = 0; LADEN[i]; i++) { size_t l = strlen(LADEN[i]); if (!strncmp(s, LADEN[i], l)) return n > l && n <= 48 && s[l] != '-' && strspn(s + l, "0123456789abcdefghijklmnopqrstuvwxyz-") == n - l; }
    return false;
}
const char *zugriff_playden_schluessel(arena *a, const cJSON *e)
{
    const cJSON *st = cJSON_GetObjectItem(e, "store"), *ap = cJSON_GetObjectItemCaseSensitive(e, "app_id");
    if (!cJSON_IsNumber(ap) || ap->valuedouble < 1 || ap->valuedouble > 4294967295.0 || ap->valuedouble != (double)(unsigned long long)ap->valuedouble) return NULL;
    if (!st) return a_fmt(a, "%llu", (unsigned long long)ap->valuedouble);
    const cJSON *g = cJSON_GetObjectItemCaseSensitive(e, "game");
    const char *s = cJSON_IsString(st) && st->valuestring && cJSON_IsString(g) && g->valuestring ? VERB(a, st->valuestring, "-", g->valuestring) : NULL;
    return s && zugriff_playden_schluessel_gut(s) ? s : NULL;
}
static antwort d_playden_web(dz *d, arena *a, bool beenden)
{
    const char *t = env(d, "PLAYDEN_WEB");                            /* Test am PC: Zustand in der Datei playden_web.zu im Testordner */
    if (t) {
        const char *zf = VERB(a, d->o.test_hier ? d->o.test_hier : ".", "/playden_web.zu");
        struct stat zst;
        bool zu = strcmp(t, "zu") == 0 || stat(zf, &zst) == 0;
        if (!beenden && !strcmp(t, "unklar")) { static int mal = 0; if (mal++ < 2) return A(a, 502, "502 keine Antwort von Playden (1 Ports ohne klare Antwort)"); zu = true; }   /* F-130: erst beim dritten Mal eindeutig */
        if (!beenden) return zu ? A(a, 250, "250 keine Antwort") : A(a, 200, "200 Playden 0.10.0 antwortet");
        if (zu) return A(a, 200, "200 beendet");
        if (strcmp(t, "bleibt") == 0) return A(a, 551, "551 Playden hat sich nach 120 s nicht beendet");
#ifdef KERN_LOESCHEN
        int fd = open(zf, O_WRONLY | O_CREAT | O_CLOEXEC, 0666); if (fd >= 0) close(fd);
        return A(a, 200, "200 beendet");
#else
        return A(a, 550, "550 nicht eingebaut");
#endif
    }
    if (!zugriff_playden) return A(a, 502, "502 no");
    const char *tx = "";
    int r = zugriff_playden(a, beenden, &tx);
    if (!beenden) return r == 1 ? A(a, 200, VERB(a, "200 ", tx)) : r == 0 ? A(a, 250, VERB(a, "250 ", tx)) : A(a, 502, VERB(a, "502 ", tx));
    return r == 1 ? A(a, 200, VERB(a, "200 ", tx)) : A(a, 551, VERB(a, "551 ", tx));
}
#ifdef KERN_LOESCHEN
/* Ende des JSON-Werts ab i (Leerraum davor wird übersprungen); -1 = kaputt. Nur Aufbau, keine Bedeutung. */
static long js_ws(const char *s, size_t n, size_t i) { while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++; return (long)i; }
static long js_ende(const char *s, size_t n, size_t i)
{
    i = (size_t)js_ws(s, n, i);
    if (i >= n) return -1;
    if (s[i] == '"') { for (i++; i < n; i++) { if (s[i] == '\\') { i++; continue; } if (s[i] == '"') return (long)i + 1; } return -1; }
    if (s[i] == '{' || s[i] == '[') {
        int tiefe = 0;
        for (; i < n; i++) {
            char c = s[i];
            if (c == '"') { for (i++; i < n && s[i] != '"'; i++) if (s[i] == '\\') i++; if (i >= n) return -1; continue; }
            if (c == '{' || c == '[') { if (++tiefe > 64) return -1; }
            else if (c == '}' || c == ']') { if (--tiefe == 0) return (long)i + 1; }
        }
        return -1;
    }
    size_t a = i;
    while (i < n && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\t' && s[i] != '\r' && s[i] != '\n') i++;
    return i > a ? (long)i : -1;
}
typedef struct { long anf, ende; } js_spanne;
/* Elemente des Arrays "name" im obersten Objekt: Anzahl (höchstens max), -1 = nicht da oder kaputt */
static int js_feld_elemente(const char *s, size_t n, const char *name, js_spanne *el, int max, long *arr_anf)
{
    long i = js_ws(s, n, 0);
    if ((size_t)i >= n || s[i] != '{') return -1;
    i++;
    for (;;) {
        i = js_ws(s, n, (size_t)i);
        if ((size_t)i < n && s[i] == '}') return -1;
        long ke = js_ende(s, n, (size_t)i);
        if (ke < 0 || s[i] != '"') return -1;
        bool treffer = (size_t)(ke - i - 2) == strlen(name) && !strncmp(s + i + 1, name, strlen(name));
        i = js_ws(s, n, (size_t)ke);
        if ((size_t)i >= n || s[i] != ':') return -1;
        long va = js_ws(s, n, (size_t)i + 1), ve = js_ende(s, n, (size_t)va);
        if (ve < 0) return -1;
        if (treffer) {
            if (s[va] != '[') return -1;
            if (arr_anf) *arr_anf = va;
            int z = 0; long j = js_ws(s, n, (size_t)va + 1);
            if (s[j] == ']') return 0;
            for (;;) {
                long ea = js_ws(s, n, (size_t)j), ee = js_ende(s, n, (size_t)ea);
                if (ee < 0 || z >= max) return -1;
                el[z].anf = ea; el[z].ende = ee; z++;
                j = js_ws(s, n, (size_t)ee);
                if ((size_t)j < n && s[j] == ',') { j++; continue; }
                if ((size_t)j < n && s[j] == ']') return z;
                return -1;
            }
        }
        i = js_ws(s, n, (size_t)ve);
        if ((size_t)i < n && s[i] == ',') { i++; continue; }
        return -1;
    }
}
/* Text ohne das Element e eines Arrays (samt dem Komma davor bzw. danach) */
static char *js_ohne(arena *a, const char *s, size_t n, js_spanne e, size_t *neu_n)
{
    long von = e.anf, bis = e.ende;
    long nach = js_ws(s, n, (size_t)bis);
    if ((size_t)nach < n && s[nach] == ',') bis = nach + 1;
    else { long v = von - 1; while (v >= 0 && (s[v] == ' ' || s[v] == '\t' || s[v] == '\r' || s[v] == '\n')) v--; if (v >= 0 && s[v] == ',') von = v; }
    char *r = a_hole(a, n + 1);
    memcpy(r, s, (size_t)von); memcpy(r + von, s + bis, n - (size_t)bis); *neu_n = n - (size_t)(bis - von); r[*neu_n] = 0;
    return r;
}
static const char *js_text(const cJSON *o, const char *k) { const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k); return cJSON_IsString(v) && v->valuestring ? v->valuestring : NULL; }

/* ---- Playdens zwei Listen lesen, prüfen und ersetzen
 * NEU 1.0.10 (PS5-Test da_Chris86 12.11.2026, Mitschnitt 08:46 und Löschprotokoll 19:49): Beim Nachschauen liest PS5 Cleanup installs.json auf
 * der PS5 zuverlässig (Mitschnitt 08:46: vollständiger Inhalt) - über den Pfad, in EINEM Durchgang als Benutzer des versperrten Ordners,
 * eingerahmt von weg_ansehen (lesend_auf -> als_besitzer_oeffnen). Das Austragen ging bis dahin einen anderen Weg: eltern_oeffnen und bschritt
 * mit Ordner-Verweisen, die als PS5 Cleanup geöffnet wurden, Wechsel je Einzelschritt. Genau dieser Weg scheiterte auf der PS5 beim Lesen
 * (19:49, "Installationsliste ist nicht lesbar") wie beim Löschen der privaten Spielstände (12:46, RMDA steam-223850) - auf der PS5 hat er
 * noch nie funktioniert, am PC (test_privat: Nachbildung über Rechte des Ordners) schon. Darum hier für alles (lesen, prüfen, ersetzen) nur
 * noch der Weg des Nachschauens: Ordner und Datei über den Pfad geöffnet, ohne Verknüpfung, alles in einem Durchgang als derselbe Benutzer -
 * erst als PS5 Cleanup selbst; scheitert das an fehlenden Rechten, als Besitzer des Ordners, der den Weg versperrt (wie beim Nachschauen). */
enum { PLJ_LESEN, PLJ_PRUEFEN, PLJ_ERSETZEN };
typedef struct {
    int art; const char *ordner, *name; size_t max; arena *a;
    char *buf; size_t bn; struct stat st, sd;            /* gelesen: Inhalt, die Datei, ihr Ordner */
    const char *alt; size_t altn;                         /* PRUEFEN/ERSETZEN: so muss die Datei noch aussehen (wie gelesen) */
    struct stat alt_st, alt_sd;                           /* ... und es müssen noch dieselbe Datei und derselbe Ordner sein (Codex-Prüfung 169 (3)/(4)) */
    const char *neu; size_t neun;                         /* ERSETZEN: der neue Inhalt */
    int fehler; const char *schritt; bool geschrieben;
    bool test_kein_schreiben;                             /* nur Test (PL_KEIN_SCHREIBEN): Anlegen der neuen Datei scheitert wie ohne Recht */
} pl_job;
static bool pl_job_fehler(pl_job *j, const char *schritt, int e) { j->schritt = schritt; j->fehler = e ? e : EIO; return false; }
/* ganze Datei lesen: gewöhnliche Datei, nur ein Name, höchstens max Bytes, beim Lesen nicht gewachsen */
static bool pl_lesen_fd(pl_job *j, int fd, char **buf, size_t *bn, struct stat *st)
{
    if (fstat(fd, st) != 0) return false;
    if (!S_ISREG(st->st_mode) || st->st_nlink != 1 || st->st_size < 0 || (size_t)st->st_size > j->max) { errno = EINVAL; return false; }
    size_t soviel = (size_t)st->st_size; char *b = a_hole(j->a, soviel + 1); size_t n = 0;
    while (n < soviel) { ssize_t k = read(fd, b + n, soviel - n); if (k < 0) return false; if (k == 0) break; n += (size_t)k; }
    char x; ssize_t mehr = n == soviel ? read(fd, &x, 1) : 0;
    if (n != soviel || mehr != 0) { errno = EAGAIN; return false; }
    b[n] = 0; *buf = b; *bn = n;
    return true;
}
static bool pl_nur_lesbar(int dfd)
{
#ifdef __linux__
    struct statvfs sv; return fstatvfs(dfd, &sv) != 0 || (sv.f_flag & ST_RDONLY);
#else
    struct statfs sf; return fstatfs(dfd, &sf) != 0 || (sf.f_flags & MNT_RDONLY);
#endif
}
static bool pl_job_tu(void *c)
{
    pl_job *j = c;
    j->fehler = 0; j->schritt = NULL;
    int dfd = open(j->ordner, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dfd < 0) return pl_job_fehler(j, "Ordner öffnen", errno);
    ps5c_ordner_merken(dfd, j->ordner);
    bool ok = false;
    if (fstat(dfd, &j->sd) != 0) { pl_job_fehler(j, "Ordner ansehen", errno); goto zu; }
    /* Codex-Prüfung 169 (3)/(4): beim Prüfen und Ersetzen muss es genau der Ordner sein, der gelesen wurde - wurde unterwegs etwas gegen
     * eine Verknüpfung oder einen anderen Ordner getauscht, wird hier abgebrochen, bevor etwas geschrieben wird */
    if (j->art != PLJ_LESEN && (j->sd.st_dev != j->alt_sd.st_dev || j->sd.st_ino != j->alt_sd.st_ino || j->sd.st_uid != j->alt_sd.st_uid)) {
        pl_job_fehler(j, "Ordner seit dem Lesen getauscht", EAGAIN); goto zu; }
    int fd = openat(dfd, j->name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) { pl_job_fehler(j, "Datei öffnen", errno); goto zu; }
    bool gelesen = pl_lesen_fd(j, fd, &j->buf, &j->bn, &j->st);
    int e = errno; close(fd);
    if (!gelesen) { pl_job_fehler(j, "Datei lesen", e); goto zu; }
    if (j->art == PLJ_LESEN) { ok = true; goto zu; }
    /* prüfen und ersetzen: dieselbe Datei, unverändert seit dem Lesen? */
    if (j->st.st_dev != j->alt_st.st_dev || j->st.st_ino != j->alt_st.st_ino || j->st.st_uid != j->alt_st.st_uid
        || j->bn != j->altn || memcmp(j->buf, j->alt, j->bn) != 0) { pl_job_fehler(j, "Datei hat sich seit dem Lesen geändert", EAGAIN); goto zu; }
    /* ersetzen nur so, dass die neue Datei dem gehört, dem die alte gehört: als ihr Besitzer, in seinem Ordner mit Schreibrecht */
    uid_t ich = geteuid();
    if (j->st.st_uid != ich || j->sd.st_uid != ich) { pl_job_fehler(j, "Datei bzw. Ordner gehört einem anderen Benutzer", EACCES); goto zu; }
    if ((j->sd.st_mode & (S_IWUSR | S_IXUSR)) != (S_IWUSR | S_IXUSR)) { pl_job_fehler(j, "Ordner ohne Schreibrecht", EACCES); goto zu; }
    if (pl_nur_lesbar(dfd)) { pl_job_fehler(j, "Speicher ist nur lesbar", EROFS); goto zu; }
    /* Codex-Prüfung 169 (5) / 170 (5): Name der Zwischendatei - der erste freie von 16; Prüfen verlangt, dass einer frei ist.
     * NEU 1.0.10 (PS5-Test 13.11.2026 11:56, Hitman): auf der PS5 galten in Playdens privatem Ordner alle 16 Namen als belegt ("kein freier
     * Name für die Zwischendatei", 0 Byte gelöscht) - die Vorab-Prüfung mit fstatat zählte JEDEN Fehler außer ENOENT als "belegt" und meldete
     * dann EEXIST statt des echten Grundes. Jetzt: beim Ersetzen entscheidet das Anlegen selbst (O_CREAT|O_EXCL - nur EEXIST heißt belegt,
     * jeder andere Fehler bricht mit seinem echten Grund ab); beim reinen Prüfen (ohne Schreiben) wird der echte Grund gemeldet. */
    mode_t modus = j->st.st_mode & 07777;
    const char *tmp = NULL; int wfd = -1, te = EEXIST;
    for (int v = 0; v < 16 && !tmp; v++) {
        const char *t = VERB(j->a, ".", j->name, ".ps5cleanup-", a_fmt(j->a, "%ld-%d", (long)getpid(), v));
        if (j->art == PLJ_PRUEFEN) {
            struct stat sx;
            if (fstatat(dfd, t, &sx, AT_SYMLINK_NOFOLLOW) == 0) continue;
            if (errno == ENOENT) { tmp = t; break; }
            te = errno;
            continue;
        }
        if (j->test_kein_schreiben) { pl_job_fehler(j, "neue Datei anlegen", EACCES); goto zu; }
        wfd = openat(dfd, t, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, modus);
        if (wfd >= 0) { tmp = t; break; }
        if (errno != EEXIST) { pl_job_fehler(j, "neue Datei anlegen", errno); goto zu; }
    }
    if (!tmp) { pl_job_fehler(j, "kein freier Name für die Zwischendatei", te); goto zu; }
    if (j->art == PLJ_PRUEFEN) { ok = true; goto zu; }
    {
        size_t g = 0; ssize_t k = 0; errno = 0;
        while (g < j->neun && (k = write(wfd, j->neu + g, j->neun - g)) > 0) g += (size_t)k;
        bool w = g == j->neun && fchmod(wfd, modus) == 0 && fsync(wfd) == 0;
        int we = errno;
        if (close(wfd) != 0 && w) { w = false; we = errno; }
        if (!w) { unlinkat(dfd, tmp, 0); pl_job_fehler(j, "neue Datei schreiben", we); goto zu; }
        /* unmittelbar davor: ist es noch dieselbe Datei wie gelesen? */
        struct stat jetzt;
        if (fstatat(dfd, j->name, &jetzt, AT_SYMLINK_NOFOLLOW) != 0) {   /* NEU 1.0.10 (PS5-Test 13.11.): echter Grund statt "getauscht" */
            int fe = errno; unlinkat(dfd, tmp, 0); pl_job_fehler(j, "Datei vor dem Einsetzen ansehen", fe); goto zu; }
        if (jetzt.st_dev != j->st.st_dev || jetzt.st_ino != j->st.st_ino || jetzt.st_size != j->st.st_size) {
            unlinkat(dfd, tmp, 0); pl_job_fehler(j, "Datei inzwischen getauscht", EAGAIN); goto zu; }
        if (renameat(dfd, tmp, dfd, j->name) != 0) { int re = errno; unlinkat(dfd, tmp, 0); pl_job_fehler(j, "neue Datei einsetzen", re); goto zu; }
        j->geschrieben = true;
        fsync(dfd);
        /* gegenlesen: steht genau das Neue drin? */
        int rfd = openat(dfd, j->name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
        char *nb = NULL; size_t nn = 0; struct stat ns;
        bool gl = rfd >= 0 && pl_lesen_fd(j, rfd, &nb, &nn, &ns);
        if (rfd >= 0) close(rfd);
        if (!gl || nn != j->neun || memcmp(nb, j->neu, nn) != 0) { pl_job_fehler(j, "Gegenlesen nach dem Schreiben", EIO); goto zu; }
        j->st = ns; j->buf = nb; j->bn = nn;
        ok = true;
    }
zu:
    close(dfd);
    return ok;
}
static _Thread_local const char *g_pl_grund = NULL;
/* v = Datei. 1 = gemacht, 0 = (nur beim Lesen) Datei bzw. Ordner nicht da, -1 = nicht gegangen (Grund in g_pl_grund, j->geschrieben sagt,
 * ob die Datei trotzdem ersetzt wurde) */
static int pl_machen(dz *d, arena *a, const char *v, pl_job *j)
{
    g_pl_grund = NULL;
    const char *sl = strrchr(v, '/');
    if (!sl || sl == v) { g_pl_grund = "Weg: ungültig"; return -1; }
    const char *vo = a_kopie_n(a, v, (size_t)(sl - v));
    j->ordner = echt(d, a, vo); j->name = sl + 1; j->a = a; j->geschrieben = false; j->fehler = 0; j->schritt = NULL;
    {   /* nur Test: "1" = jede Liste; ein Dateiname = nur diese, und erst, wenn sich ihr Inhalt ändert (Prüfung 817 P3-2: die Vorprüfung klappt, das Austragen nicht) */
        const char *ks = env(d, "PL_KEIN_SCHREIBEN");
        j->test_kein_schreiben = ks && (!strcmp(ks, "1") || (!strcmp(ks, j->name) && j->neu && (j->neun != j->altn || memcmp(j->neu, j->alt, j->neun) != 0)));
    }
    /* 1. als PS5 Cleanup selbst - eingerahmt wie beim Wechsel (Weg ohne Verknüpfung, vorher und nachher derselbe) */
    weg_auftrag w = { d, a, vo, pl_job_tu, j, { 0 } };
    errno = 0;
    bool ok = !zugriff_rechte_kaputt && weg_tu(&w);
    int e = j->fehler ? j->fehler : errno;
    weg_kette k = w.vor;
    bool selbst_weg_fehlt = !ok && !j->fehler && e == ENOENT;
    /* 2. an fehlenden Rechten gescheitert: genau wie beim Nachschauen als Besitzer des Ordners, der den Weg versperrt */
    if (!ok && !j->geschrieben && rechte_fehler(e)) {
        j->fehler = 0; j->schritt = NULL; errno = 0;
        ok = als_besitzer_nochmal(d, a, vo, pl_job_tu, j, &k);
        e = j->fehler ? j->fehler : errno;
        if (!ok && !j->fehler) j->schritt = "als Besitzer";
    }
    if (ok && (k.n < 1 || j->sd.st_dev != k.dev[k.n - 1] || j->sd.st_ino != k.ino[k.n - 1])) { ok = false; j->schritt = "Ordner inzwischen getauscht"; e = EAGAIN; }
    if (ok) return 1;
    if (j->art == PLJ_LESEN && e == ENOENT && (selbst_weg_fehlt || (j->schritt && !strcmp(j->schritt, "Datei öffnen")))) return 0;
    g_pl_grund = VERB(a, j->schritt ? j->schritt : "Weg ansehen", ": ", strerror(e ? e : EIO));
    return -1;
}
static int pl_lies(dz *d, arena *a, const char *v, size_t max, pl_job *j)
{
    memset(j, 0, sizeof *j); j->art = PLJ_LESEN; j->max = max;
    return pl_machen(d, a, v, j);
}
/* gelesene Datei (j aus pl_lies) prüfen bzw. ersetzen - nur, wenn es noch dieselbe Datei im selben Ordner ist und sie genau so aussieht.
 * *aus (darf NULL sein): der Stand danach (beim Ersetzen die neue Datei) */
static int pl_aendern(dz *d, arena *a, const char *v, const pl_job *gelesen, int art, const char *neu, size_t neun, pl_job *aus)
{
    pl_job j; memset(&j, 0, sizeof j);
    j.art = art; j.max = gelesen->max; j.alt = gelesen->buf; j.altn = gelesen->bn; j.alt_st = gelesen->st; j.alt_sd = gelesen->sd; j.neu = neu; j.neun = neun;
    int r = pl_machen(d, a, v, &j);
    if (aus) *aus = j;
    if (r < 0 && j.geschrieben) return -2;   /* ersetzt, aber nicht bestätigt */
    return r;
}
#define PL_INSTALLS "/user/data/playden/runtime-state/installs.json"
/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40, ShadowMount): "SITE SM-QUELLE-WEG" Zeile - die Zeile (eine Spielquelle) aus ShadowMounts Liste
 * /data/shadowmount/manual.lst austragen (ShadowMountPlus sm_paths.h MANUAL_LIST_FILE; docs/api.md "/api/v1/manual/remove": "Remove matching
 * source lines from manual.lst"). Wie Playden (runtime_host.cpp RetireTitle) soll ShadowMount eine entfernte Quelle nicht mehr suchen.
 * Nur genau gleiche Zeilen (ohne \r und abschließendes /), alles andere Byte für Byte gleich; derselbe sichere Weg wie Playdens Listen
 * (pl_lies/pl_aendern: Zwischendatei, Besitzer und Rechte wie vorher, in einem Schritt getauscht, gegengelesen).
 * 200 = ausgetragen, 226 = stand nicht drin (oder keine Liste), sonst nichts geändert. Der Kern ruft es nur, wenn ShadowMount angehalten ist. */
#define SM_MANUELL "/user/data/shadowmount/manual.lst"
static size_t sm_zeile_kern(const char *z, size_t l)   /* Länge ohne \r, Leerzeichen und abschließendes / */
{
    while (l && (z[l - 1] == '\r' || z[l - 1] == ' ' || z[l - 1] == '\t')) l--;
    while (l > 1 && z[l - 1] == '/') l--;
    return l;
}
static antwort d_sm_quelle_weg(dz *d, arena *a, const char *zeile)
{
    if (!zeile || zeile[0] != '/' || strchr(zeile, '\n') || strstr(zeile, "/../") || strlen(zeile) > 1000) return A(a, 550, "550 keine Spielquelle");
    size_t zl = sm_zeile_kern(zeile, strlen(zeile));
    pl_job j; int r = pl_lies(d, a, SM_MANUELL, 1u << 20, &j);
    if (r == 0) return A(a, 226, "226 ShadowMount hat keine Liste manual.lst");
    if (r < 0) return A(a, 550, VERB(a, "550 ShadowMounts Liste ist nicht lesbar (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
    if (memchr(j.buf, 0, j.bn)) return A(a, 550, "550 ShadowMounts Liste sieht anders aus als erwartet - nichts geändert");
    char *neu = a_hole(a, j.bn + 1); size_t nn = 0; int weg = 0;
    for (size_t i = 0; i < j.bn; ) {
        const char *e = memchr(j.buf + i, '\n', j.bn - i); size_t l = e ? (size_t)(e - (j.buf + i)) + 1 : j.bn - i;
        size_t kl = sm_zeile_kern(j.buf + i, l - (e ? 1 : 0));
        if (kl == zl && !memcmp(j.buf + i, zeile, zl)) weg++;
        else { memcpy(neu + nn, j.buf + i, l); nn += l; }
        i += l;
    }
    if (!weg) return A(a, 226, "226 stand nicht in ShadowMounts Liste");
    if (env(d, "SM_KEIN_SCHREIBEN")) return A(a, 550, "550 ShadowMounts Liste ließ sich nicht schreiben (Test) - nichts geändert");   /* nur Test */
    int w = pl_aendern(d, a, SM_MANUELL, &j, PLJ_ERSETZEN, neu, nn, NULL);
    if (w == 1) return A(a, 200, a_fmt(a, "200 aus ShadowMounts Liste ausgetragen: %d Zeile(n)", weg));
    if (w == -2) return A(a, 551, VERB(a, "551 ShadowMounts Liste geschrieben, aber nicht bestätigt (", g_pl_grund ? g_pl_grund : "?", ")"));
    return A(a, 550, VERB(a, "550 ShadowMounts Liste ließ sich nicht schreiben (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
}
#define PL_REGISTER "/user/data/playden-games/.playden-games"
/* NEU 2.1 (F-131, Test an der PS5 .24 am 2.1.2027): ein importiertes Spiel (Schlüssel "local-<Nummer>") steht außerdem in Playdens Importliste
 * runtime-state/imports.json - blieb es dort stehen, zeigte Playden es weiter an. Wie Playdens eigenes "Uninstall" bzw. "Remove" (stores/local/
 * import_store.cpp MoveToRemoved, Stand 1.1.2027): der Eintrag wandert von "games" nach "removed" (Nummer, Laufwerk, Ordner, Programm) - importiert
 * man denselben Ordner noch einmal, findet Playden die aufgehobenen Spielstände wieder. Ein älterer Eintrag für denselben Ordner fällt weg, alle
 * anderen Einträge bleiben Byte für Byte gleich. Antwort NULL = gut (drin sagt, ob es etwas zu tun gibt), sonst der Grund - dann ist nichts geändert */
#define PL_IMPORTE "/user/data/playden/runtime-state/imports.json"
#define PL_IMPORTE_MAX 1000   /* import_store.h kMaxGames/kMaxRemoved */
typedef struct { pl_job alt; bool drin; char *neu; size_t neun; } pl_import;
static bool pl_usb_name(const char *v) { return !strncmp(v, "usb", 3) && v[3] >= '0' && v[3] <= '9' && !v[4]; }
static const char *pl_import_bauen(dz *d, arena *a, const char *schluessel, pl_import *im)
{
    memset(im, 0, sizeof *im);
    if (!schluessel || strncmp(schluessel, "local-", 6) != 0) return NULL;
    const char *nr = schluessel + 6;
    int r = pl_lies(d, a, PL_IMPORTE, 4u << 20, &im->alt);
    if (r == 0) return NULL;
    if (r < 0) return VERB(a, "550 Playdens Importliste ist nicht lesbar (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert");
    const char *s = im->alt.buf; const size_t n = im->alt.bn;
    if (memchr(s, 0, n)) return "550 Playdens Importliste sieht anders aus als erwartet - nichts geändert";
    {
        cJSON *o = cJSON_ParseWithOpts(s, NULL, true);
        const cJSON *v = o ? cJSON_GetObjectItemCaseSensitive(o, "version") : NULL;
        bool gut = cJSON_IsNumber(v) && v->valuedouble == 1;
        cJSON_Delete(o);
        if (!gut) return "550 Playdens Importliste hat eine unbekannte Fassung - nichts geändert";
    }
    js_spanne *g = a_hole(a, (PL_IMPORTE_MAX + 1) * sizeof *g), *w = a_hole(a, (PL_IMPORTE_MAX + 1) * sizeof *w), *c = a_hole(a, (PL_IMPORTE_MAX + 1) * sizeof *c);
    int ng = js_feld_elemente(s, n, "games", g, PL_IMPORTE_MAX + 1, NULL), nw = js_feld_elemente(s, n, "removed", w, PL_IMPORTE_MAX + 1, NULL);
    if (ng < 0 || nw < 0) return "550 Playdens Importliste ist nicht so aufgebaut wie erwartet - nichts geändert";
    int wo = -1, treffer = 0; const char *vol = NULL, *ordn = NULL, *prog = NULL, *zust = NULL;
    for (int i = 0; i < ng; i++) {
        cJSON *e = cJSON_ParseWithOpts(a_kopie_n(a, s + g[i].anf, (size_t)(g[i].ende - g[i].anf)), NULL, true);
        const char *t = e ? js_text(e, "id") : NULL;
        if (t && !strcmp(t, nr)) {
            const char *v = js_text(e, "volume"), *f = js_text(e, "folder"), *p = js_text(e, "program"), *z = js_text(e, "state");
            treffer++; wo = i; vol = v ? a_kopie(a, v) : NULL; ordn = f ? a_kopie(a, f) : NULL; prog = p ? a_kopie(a, p) : NULL; zust = z ? a_kopie(a, z) : NULL;
        }
        cJSON_Delete(e);
    }
    if (treffer == 0) return NULL;
    if (treffer > 1) return "550 das Spiel steht zweimal in Playdens Importliste - nichts geändert";
    if (!vol || !ordn || !prog || !zust) return "550 Playdens Importliste ist nicht so aufgebaut wie erwartet - nichts geändert";
    if (strcmp(zust, "copied") != 0 && strcmp(zust, "in_place") != 0) return "550 Playden kopiert dieses importierte Spiel gerade - nichts geändert";
    size_t tn = 0; char *t = js_ohne(a, s, n, g[wo], &tn);
    nw = js_feld_elemente(t, tn, "removed", w, PL_IMPORTE_MAX + 1, NULL);
    int bleiben = 0;
    for (int i = nw - 1; i >= 0; i--) {   /* von hinten: die Stellen davor bleiben gültig */
        cJSON *e = cJSON_ParseWithOpts(a_kopie_n(a, t + w[i].anf, (size_t)(w[i].ende - w[i].anf)), NULL, true);
        const char *v = e ? js_text(e, "volume") : NULL, *f = e ? js_text(e, "folder") : NULL, *x = e ? js_text(e, "id") : NULL;
        bool weg = (x && !strcmp(x, nr)) || (v && f && !strcmp(f, ordn) && (!strcmp(v, vol) || (pl_usb_name(v) && pl_usb_name(vol)))) || bleiben >= PL_IMPORTE_MAX - 1;
        cJSON_Delete(e);
        if (weg) t = js_ohne(a, t, tn, w[i], &tn); else bleiben++;
    }
    cJSON *neu = cJSON_CreateObject(); char *nt = NULL;
    if (neu && cJSON_AddStringToObject(neu, "id", nr) && cJSON_AddStringToObject(neu, "volume", vol) && cJSON_AddStringToObject(neu, "folder", ordn) && cJSON_AddStringToObject(neu, "program", prog)) nt = cJSON_PrintUnformatted(neu);
    const char *zeile = nt ? a_kopie(a, nt) : NULL;
    cJSON_free(nt); cJSON_Delete(neu);
    long anf = -1; int nr2 = js_feld_elemente(t, tn, "removed", w, PL_IMPORTE_MAX + 1, &anf);
    long ende = nr2 == bleiben && anf >= 0 ? js_ende(t, tn, (size_t)anf) : -1;
    if (!zeile || ende < 0) return "550 Prüfung der neuen Importliste fehlgeschlagen - nichts geändert";
    im->neu = VERB(a, a_kopie_n(a, t, (size_t)ende - 1), bleiben ? "," : "", zeile, t + ende - 1); im->neun = strlen(im->neu);
    /* so geprüft, wie Playden sie liest: alle anderen Spiele gleich, das Spiel genau einmal - als entfernt */
    cJSON *o = cJSON_ParseWithOpts(im->neu, NULL, true);
    bool gut = o && cJSON_IsObject(o) && js_feld_elemente(im->neu, im->neun, "games", c, PL_IMPORTE_MAX + 1, NULL) == ng - 1;
    cJSON_Delete(o);
    for (int i = 0, q = 0; gut && i < ng; i++) { if (i == wo) continue; size_t l = (size_t)(g[i].ende - g[i].anf); if ((size_t)(c[q].ende - c[q].anf) != l || memcmp(s + g[i].anf, im->neu + c[q].anf, l)) gut = false; q++; }
    if (gut && js_feld_elemente(im->neu, im->neun, "removed", c, PL_IMPORTE_MAX + 1, NULL) != bleiben + 1) gut = false;
    const char *erst = gut ? strstr(im->neu, nr) : NULL;
    if (!erst || strstr(erst + 1, nr)) return "550 Prüfung der neuen Importliste fehlgeschlagen - nichts geändert";
    im->drin = true;
    return NULL;
}
/* "SITE PLAYDEN-AUSTRAGEN" bzw. (nur_pruefen) "SITE PLAYDEN-PRUEFEN": arg = "<Kennung>[:<Schlüssel>]". Prüfen macht alles wie das Austragen
 * (lesen, Aufbau, Eintrag eindeutig, keine laufende Arbeit, neue Listen gebaut und geprüft) und schreibt dann jede Liste, die das Austragen
 * ändern würde, MIT IHREM BISHERIGEN INHALT auf genau demselben Weg neu (Zwischendatei, Besitzer, Rechte, Einsetzen, Gegenlesen).
 * NEU 1.0.10 (da_Chris86 12.11.2026 22:40, Fallout-Test 19:49: 10,3 GB gelöscht, dann scheiterte Playdens Liste): bis dahin prüfte die
 * Vorprüfung nur Rechte-Bits - ob das Schreiben auf der Konsole wirklich geht, zeigte erst der echte Versuch NACH dem Löschen. Jetzt ist
 * das Schreiben selbst vorher bewiesen; inhaltlich ändert die Vorprüfung nichts (gleicher Inhalt, gleiche Rechte, gleicher Besitzer). */
/* pruefart: 0 = austragen, 1 = prüfen samt Schreibbeweis (gleicher Inhalt), 2 = nur prüfen ohne zu schreiben ("SITE PLAYDEN-PRUEFEN?", Testmodus) */
static antwort d_playden_austragen(dz *d, arena *a, const char *arg, int pruefart)
{
    bool nur_pruefen = pruefart != 0;
    /* der Schlüssel (Steam-App-Nummer) aus der Suche gilt nur, wenn das Spiel nicht mehr in der Installationsliste steht (Codex-Prüfung 163 (6):
     * ein früherer Versuch hat sie schon geändert, die Spieleliste aber nicht); steht es dort, muss er passen */
    const char *id = arg, *kern_schl = NULL;
    if (arg && strchr(arg, ':')) { id = a_kopie_n(a, arg, (size_t)(strchr(arg, ':') - arg)); kern_schl = strchr(arg, ':') + 1; }
    if (kern_schl && !zugriff_playden_schluessel_gut(kern_schl)) kern_schl = NULL;
    if (!id || strlen(id) != 9 || strncmp(id, "FAKE78", 6) != 0 || id[6] < '0' || id[6] > '9' || id[7] < '0' || id[7] > '9' || id[8] < '0' || id[8] > '9')
        return A(a, 550, "550 keine Kennung eines Playden-Spiels");
    pl_job jl; int r = pl_lies(d, a, PL_INSTALLS, 4u << 20, &jl);
    char *j = jl.buf; size_t jn = jl.bn; mode_t jmod = jl.st.st_mode & 07777;
    if (r == 0 && !kern_schl) return A(a, 226, "226 Playdens Installationsliste gibt es nicht (Playden ist entfernt) - nichts auszutragen");
    if (r < 0) return A(a, 550, VERB(a, "550 Playdens Installationsliste ist nicht lesbar (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
    if (r == 0) { j = a_kopie(a, "{\"schema_version\":1,\"reservations\":[],\"installs\":[]}"); jn = strlen(j); jmod = 0600; }   /* nur noch die Spieleliste */
    if (memchr(j, 0, jn)) return A(a, 550, "550 Playdens Installationsliste sieht anders aus als erwartet (Nullzeichen) - nichts geändert");
    if ((jmod & ~(mode_t)0666) != 0 || (jmod & 0600) != 0600)
        return A(a, 550, a_fmt(a, "550 Playdens Installationsliste hat ungewöhnliche Rechte (%o) - nichts geändert", (unsigned)jmod));
    {
        cJSON *o = cJSON_ParseWithOpts(j, NULL, true);
        const cJSON *sv = o ? cJSON_GetObjectItemCaseSensitive(o, "schema_version") : NULL;
        bool schema = cJSON_IsNumber(sv) && sv->valuedouble == 1;
        cJSON_Delete(o);
        if (!schema) return A(a, 550, "550 Playdens Installationsliste hat eine unbekannte Fassung - nichts geändert");
    }
    js_spanne in[512], rs[512];
    int ni = js_feld_elemente(j, jn, "installs", in, 512, NULL), nr = js_feld_elemente(j, jn, "reservations", rs, 512, NULL);
    if (ni < 0 || nr < 0) return A(a, 550, "550 Playdens Installationsliste ist nicht so aufgebaut wie erwartet - nichts geändert");
    int wi = -1, wr = -1, treffer_i = 0, treffer_r = 0; const char *inst_id = NULL, *schluessel = NULL;
    for (int i = 0; i < ni; i++) {
        cJSON *e = cJSON_ParseWithOpts(a_kopie_n(a, j + in[i].anf, (size_t)(in[i].ende - in[i].anf)), NULL, true);
        const char *t = e ? js_text(e, "title_id") : NULL;
        if (t && !strcmp(t, id)) {
            treffer_i++; wi = i;
            const char *ii = js_text(e, "install_id"), *zs = js_text(e, "state");
            const cJSON *jr = cJSON_GetObjectItemCaseSensitive(e, "journal");
            inst_id = ii ? a_kopie(a, ii) : NULL;
            bool ruhig = zs && (!strcmp(zs, "ready") || !strcmp(zs, "failed") || !strcmp(zs, "unavailable") || !strcmp(zs, "downloaded"));
            if (!ii || !ruhig || !cJSON_IsNull(jr)) { cJSON_Delete(e); return A(a, 550, "550 Playden ist bei diesem Spiel mitten in einer Arbeit (einrichten oder entfernen) - nichts geändert"); }
            schluessel = zugriff_playden_schluessel(a, e);   /* NEU 2.1 (F-131) */
            if (!schluessel) { cJSON_Delete(e); return A(a, 550, "550 ein Spiel aus einem Laden, den PS5 Cleanup nicht kennt - das kann nur Playden selbst austragen, nichts geändert"); }
        }
        cJSON_Delete(e);
    }
    for (int i = 0; i < nr; i++) {
        cJSON *e = cJSON_ParseWithOpts(a_kopie_n(a, j + rs[i].anf, (size_t)(rs[i].ende - rs[i].anf)), NULL, true);
        const char *t = e ? js_text(e, "title_id") : NULL, *ii = e ? js_text(e, "install_id") : NULL;
        if (t && !strcmp(t, id)) { treffer_r++; wr = i; if (!inst_id || !ii || strcmp(ii, inst_id) != 0) wr = -2; }
        cJSON_Delete(e);
    }
    bool in_liste = true;
    if (treffer_i == 0 && treffer_r == 0) { in_liste = false; schluessel = kern_schl; }
    else if (kern_schl && schluessel && strcmp(kern_schl, schluessel) != 0) return A(a, 550, "550 die Nummer des Spiels in Playdens Liste hat sich seit der Suche geändert - nichts geändert");
    else if (treffer_i != 1 || treffer_r != 1 || wi < 0 || wr < 0) return A(a, 550, "550 das Spiel steht in Playdens Liste nicht eindeutig - nichts geändert");
    /* Spieleliste: genau eine Zeile mit diesem Schlüssel, ohne laufende Arbeit (Download, Update, Verschieben, Entfernen) */
    pl_job jg; memset(&jg, 0, sizeof jg);
    int rg = schluessel ? pl_lies(d, a, PL_REGISTER, 1u << 20, &jg) : 0;
    if (rg < 0) return A(a, 550, VERB(a, "550 Playdens Spieleliste ist nicht lesbar (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
    char *g = jg.buf; size_t gn = jg.bn;
    char *gneu = NULL; size_t gneu_n = 0; int gzeilen = 0;
    if (rg > 0) {
        if (memchr(g, 0, gn)) return A(a, 550, "550 Playdens Spieleliste sieht anders aus als erwartet - nichts geändert");
        gneu = a_hole(a, gn + 1);
        size_t sl = strlen(schluessel);
        for (size_t i = 0; i < gn; ) {
            const char *e = memchr(g + i, '\n', gn - i); size_t l = e ? (size_t)(e - (g + i)) + 1 : gn - i;
            bool diese = l > sl && !strncmp(g + i, schluessel, sl) && (g[i + sl] == '\t' || g[i + sl] == '\n' || g[i + sl] == '\r');
            if (diese) {
                const char *z = a_kopie_n(a, g + i, l);
                const char *f3 = strchr(z, '\t'); f3 = f3 ? strchr(f3 + 1, '\t') : NULL;   /* drittes Feld: Größe - 0 = Download in der Warteschlange */
                bool wartet = !f3 || (f3[1] == '0' && (f3[2] == '\t' || f3[2] == '\n' || f3[2] == '\r' || f3[2] == 0));
                if (strstr(z, "\tremoving") || strstr(z, "\tupdate") || strstr(z, "\tmove=") || strstr(z, "\tpaused") || wartet)
                    return A(a, 550, "550 Playden hat bei diesem Spiel noch eine Arbeit offen (Download, Update, Verschieben) - nichts geändert");
                gzeilen++;
            } else { memcpy(gneu + gneu_n, g + i, l); gneu_n += l; }
            i += l;
        }
        if (gzeilen > 1) return A(a, 550, "550 das Spiel steht zweimal in Playdens Spieleliste - nichts geändert");
    }
    pl_import im; const char *imf = pl_import_bauen(d, a, schluessel, &im);   /* NEU 2.1 (F-131) */
    if (imf) return A(a, 550, imf);
    if (!in_liste && gzeilen == 0 && !im.drin) return A(a, 226, "226 Playden führt das Spiel in keiner Liste");
    /* neue Installationsliste: genau die beiden Einträge weg, sonst alles gleich - und so geprüft, wie Playden sie liest */
    char *t2 = NULL; size_t n2 = 0;
    if (in_liste) {
        js_spanne a1 = in[wi], a2 = rs[wr];
        size_t n1 = 0; char *t1;
        if (a1.anf > a2.anf) { t1 = js_ohne(a, j, jn, a1, &n1); js_spanne e2[512]; int z = js_feld_elemente(t1, n1, "reservations", e2, 512, NULL); if (z != nr) return A(a, 550, "550 Prüfung der neuen Liste fehlgeschlagen - nichts geändert"); t2 = js_ohne(a, t1, n1, e2[wr], &n2); }
        else { t1 = js_ohne(a, j, jn, a2, &n1); js_spanne e1[512]; int z = js_feld_elemente(t1, n1, "installs", e1, 512, NULL); if (z != ni) return A(a, 550, "550 Prüfung der neuen Liste fehlgeschlagen - nichts geändert"); t2 = js_ohne(a, t1, n1, e1[wi], &n2); }
        js_spanne c1[512], c2[512];
        int ki = js_feld_elemente(t2, n2, "installs", c1, 512, NULL), kr = js_feld_elemente(t2, n2, "reservations", c2, 512, NULL);
        cJSON *o = cJSON_ParseWithOpts(t2, NULL, true);
        bool gut = o && cJSON_IsObject(o) && ki == ni - 1 && kr == nr - 1 && !strstr(t2, VERB(a, "\"", id, "\""));
        const cJSON *sv = o ? cJSON_GetObjectItemCaseSensitive(o, "schema_version") : NULL;
        if (!cJSON_IsNumber(sv) || sv->valuedouble != 1) gut = false;
        cJSON_Delete(o);
        for (int i = 0, q = 0; gut && i < ni; i++) { if (i == wi) continue; size_t l = (size_t)(in[i].ende - in[i].anf); if ((size_t)(c1[q].ende - c1[q].anf) != l || memcmp(j + in[i].anf, t2 + c1[q].anf, l)) gut = false; q++; }
        for (int i = 0, q = 0; gut && i < nr; i++) { if (i == wr) continue; size_t l = (size_t)(rs[i].ende - rs[i].anf); if ((size_t)(c2[q].ende - c2[q].anf) != l || memcmp(j + rs[i].anf, t2 + c2[q].anf, l)) gut = false; q++; }
        if (!gut) return A(a, 550, "550 Prüfung der neuen Installationsliste fehlgeschlagen - nichts geändert");
    }
    const char *was = VERB(a, "Installationsliste ", in_liste ? "ja" : "war nicht drin", ", Spieleliste ", gzeilen ? "ja" : "war nicht drin", im.drin ? ", Importliste ja" : "");
    if (nur_pruefen) {
        /* lassen sich beide so ersetzen, wie es das Austragen gleich täte? Bewiesen durch Ersetzen mit dem bisherigen Inhalt (siehe oben).
         * Im Testmodus (pruefart 2) wie bis 22:40 nur die Bedingungen, ohne zu schreiben - der Testmodus verändert auf der Konsole nichts */
        int pa = pruefart == 2 ? PLJ_PRUEFEN : PLJ_ERSETZEN;
        if (in_liste && pl_aendern(d, a, PL_INSTALLS, &jl, pa, pa == PLJ_ERSETZEN ? j : NULL, pa == PLJ_ERSETZEN ? jn : 0, NULL) != 1)
            return A(a, 550, VERB(a, "550 Playdens Installationsliste ließe sich nicht ändern (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
        if (gzeilen == 1 && pl_aendern(d, a, PL_REGISTER, &jg, pa, pa == PLJ_ERSETZEN ? g : NULL, pa == PLJ_ERSETZEN ? gn : 0, NULL) != 1)
            return A(a, 550, VERB(a, "550 Playdens Spieleliste ließe sich nicht ändern (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
        if (im.drin && pl_aendern(d, a, PL_IMPORTE, &im.alt, pa, pa == PLJ_ERSETZEN ? im.alt.buf : NULL, pa == PLJ_ERSETZEN ? im.alt.bn : 0, NULL) != 1)
            return A(a, 550, VERB(a, "550 Playdens Importliste ließe sich nicht ändern (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
        return A(a, 200, VERB(a, "200 austragbar: ", was));
    }
    /* Reihenfolge wie Playdens Uninstall: erst der Eintrag (runtime_host.cpp EraseAfterUnregister), dann die Spieleliste (SaveRegistry) */
    pl_job jneu; memset(&jneu, 0, sizeof jneu);
    if (in_liste) {
        int w1 = pl_aendern(d, a, PL_INSTALLS, &jl, PLJ_ERSETZEN, t2, n2, &jneu);
        if (w1 == -2) return A(a, 551, VERB(a, "551 Playdens Installationsliste geschrieben, aber nicht bestätigt (", g_pl_grund ? g_pl_grund : "?", ")"));
        if (w1 != 1) return A(a, 550, VERB(a, "550 Playdens Installationsliste ließ sich nicht schreiben (", g_pl_grund ? g_pl_grund : "?", ") - nichts geändert"));
    }
    pl_job jgneu; memset(&jgneu, 0, sizeof jgneu);
    if (gzeilen == 1) {
        int w2 = pl_aendern(d, a, PL_REGISTER, &jg, PLJ_ERSETZEN, gneu, gneu_n, &jgneu);
        if (w2 != 1) {
            const char *e = g_pl_grund ? g_pl_grund : "?";
            if (w2 == -2) return A(a, 551, VERB(a, "551 Playdens Spieleliste geschrieben, aber nicht bestätigt (", e, ")"));
            /* Codex-Prüfung 163 (6): die Installationsliste wieder so, wie sie war - kein halber Zustand */
            bool zurueck = !in_liste;
            if (in_liste) zurueck = pl_aendern(d, a, PL_INSTALLS, &jneu, PLJ_ERSETZEN, j, jn, NULL) == 1;   /* jneu: die eben geschriebene Datei */
            return zurueck ? A(a, 550, VERB(a, "550 Playdens Spieleliste ließ sich nicht schreiben (", e, ") - nichts geändert"))
                           : A(a, 551, VERB(a, "551 aus der Installationsliste ausgetragen, die Spieleliste ließ sich aber nicht schreiben (", e, ")"));
        }
    }
    if (im.drin) {   /* NEU 2.1 (F-131): zuletzt die Importliste; klappt sie nicht, stehen die beiden anderen wieder wie vorher da */
        int w3 = pl_aendern(d, a, PL_IMPORTE, &im.alt, PLJ_ERSETZEN, im.neu, im.neun, NULL);
        if (w3 != 1) {
            const char *e = g_pl_grund ? g_pl_grund : "?";
            if (w3 == -2) return A(a, 551, VERB(a, "551 Playdens Importliste geschrieben, aber nicht bestätigt (", e, ")"));
            bool zg = gzeilen != 1 || pl_aendern(d, a, PL_REGISTER, &jgneu, PLJ_ERSETZEN, g, gn, NULL) == 1;
            bool zi = !in_liste || pl_aendern(d, a, PL_INSTALLS, &jneu, PLJ_ERSETZEN, j, jn, NULL) == 1;
            return zg && zi ? A(a, 550, VERB(a, "550 Playdens Importliste ließ sich nicht schreiben (", e, ") - nichts geändert"))
                            : A(a, 551, VERB(a, "551 aus Playdens anderen Listen ausgetragen, die Importliste ließ sich aber nicht schreiben (", e, ")"));
        }
    }
    /* nachher: steht das Spiel wirklich nirgends mehr? */
    pl_job j1, j2; memset(&j2, 0, sizeof j2);
    int r1 = pl_lies(d, a, PL_INSTALLS, 4u << 20, &j1);
    int r2 = schluessel ? pl_lies(d, a, PL_REGISTER, 1u << 20, &j2) : 0;
    bool noch = r1 < 0 || r2 < 0;
    if (im.drin) { pl_import i2; if (pl_import_bauen(d, a, schluessel, &i2) || i2.drin) noch = true; }
    for (size_t i = 0; r2 > 0 && i < j2.bn && !noch; ) {
        size_t sl = strlen(schluessel);
        if (!strncmp(j2.buf + i, schluessel, sl) && (j2.buf[i + sl] == '\t' || j2.buf[i + sl] == '\n' || j2.buf[i + sl] == '\r' || j2.buf[i + sl] == 0)) noch = true;
        const char *e = memchr(j2.buf + i, '\n', j2.bn - i); i = e ? (size_t)(e - j2.buf) + 1 : j2.bn;
    }
    if (r1 > 0 && strstr(j1.buf, VERB(a, "\"", id, "\""))) noch = true;
    return !noch ? A(a, 200, VERB(a, "200 ausgetragen: ", was)) : A(a, 551, "551 nach dem Austragen steht das Spiel noch in einer Liste von Playden");
}
/* NEU 1.0.10 (PS5-Test 12.11.2026): "SITE PLAYDEN-PROBE" - nur lesen: lassen sich Playdens zwei Listen auf dem Weg des Austragens lesen?
 * Beim Nachschauen aufgerufen, damit das Protokoll es schon vor dem Löschen zeigt. Verändert nichts. */
static antwort d_playden_probe(dz *d, arena *a)
{
    pl_job j1, j2;
    int r1 = pl_lies(d, a, PL_INSTALLS, 4u << 20, &j1); const char *g1 = g_pl_grund;
    int r2 = pl_lies(d, a, PL_REGISTER, 1u << 20, &j2); const char *g2 = g_pl_grund;
    const char *e1 = r1 > 0 ? a_fmt(a, "lesbar (%zu Byte)", j1.bn) : r1 == 0 ? "nicht vorhanden" : VERB(a, "NICHT lesbar (", g1 ? g1 : "?", ")");
    const char *e2 = r2 > 0 ? a_fmt(a, "lesbar (%zu Byte)", j2.bn) : r2 == 0 ? "nicht vorhanden" : VERB(a, "NICHT lesbar (", g2 ? g2 : "?", ")");
    return A(a, r1 >= 0 && r2 >= 0 ? 200 : 550, VERB(a, r1 >= 0 && r2 >= 0 ? "200 " : "550 ", "Installationsliste ", e1, ", Spieleliste ", e2));
}
#endif

#ifdef KERN_LOESCHEN
static antwort d_befehl_loeschen(dz *d, arena *a, const char *befehl, const char *pfad);
static antwort d_rechte_besitzer(dz *d, arena *a, const char *pfad, bool zurueck);   /* NEU 1.5 (#744/#751) */
#endif
static antwort d_befehl(zugriff *z, arena *a, const char *befehl, const char *pfad)
{
    dz *d = z->zustand;
    if (STIRBT(d, pfad ? VERB(a, befehl, " ", pfad) : befehl)) return TOT;
    if (strcmp(befehl, BEF_NOOP) == 0) return A(a, 200, "200 NOOP OK");
    /* Codex-Prüfung 126 (P1), behoben 1.0.10: nach dem Sicherheitsstopp auch keine verändernden Sony-Befehle mehr (Deinstallieren,
     * Medien, Spielstände) - nur noch Fragen ("...?") und die Liste der privaten Orte */
    if (zugriff_rechte_kaputt && befehl[0] && befehl[strlen(befehl) - 1] != '?' && strncmp(befehl, BEF_PRIVAT, sizeof BEF_PRIVAT - 1) != 0)
        return A(a, 550, "550 Rechte nicht zurueckgestellt - nichts veraendert");
    if (strncmp(befehl, BEF_UNINSTALL, sizeof BEF_UNINSTALL - 1) == 0) return d_sony(d, a, befehl, pfad);
    if (strncmp(befehl, BEF_MEDIUM, sizeof BEF_MEDIUM - 1) == 0) return d_medien(d, a, befehl, pfad);           /* NEU 1.0.7 */
    if (strncmp(befehl, BEF_SPIELSTAND, sizeof BEF_SPIELSTAND - 1) == 0) return d_spielstand(d, a, befehl, pfad);   /* NEU 1.0.7 */
    if (strncmp(befehl, BEF_PS4TR, sizeof BEF_PS4TR - 1) == 0) return d_ps4tr(d, a, befehl, pfad);   /* NEU 1.9 */
    if (strcmp(befehl, BEF_STAT_FRAGE) == 0 || strcmp(befehl, BEF_SHA_FRAGE) == 0 || strcmp(befehl, BEF_SICHERN_DATEI) == 0
        || strcmp(befehl, BEF_ZURUECK_ORDNER) == 0 || strcmp(befehl, BEF_ZURUECK_DATEI) == 0 || strcmp(befehl, BEF_ZURUECK_ALT) == 0 || strcmp(befehl, BEF_ZURUECK_RECHTE) == 0 || strcmp(befehl, BEF_ZURUECK_REST) == 0 || strcmp(befehl, BEF_SICHERUNG_SYNC) == 0 || strcmp(befehl, BEF_DB_ZEILEN_FRAGE) == 0
        || strcmp(befehl, BEF_DB_EINTRAGEN) == 0 || strcmp(befehl, BEF_PKG_INSTALL) == 0 || strcmp(befehl, BEF_KACHEL_EINTRAGEN) == 0 || strcmp(befehl, BEF_FREI_FRAGE) == 0
        || strcmp(befehl, BEF_SICHERUNG_ORDNER) == 0 || strcmp(befehl, BEF_SICHERUNG_ERSETZEN) == 0 || strcmp(befehl, BEF_SICHERUNG_WEG) == 0   /* NEU 1.9: Sichern und Wiederherstellen */
        || strcmp(befehl, BEF_ARCHIV_AUF) == 0 || strcmp(befehl, BEF_ARCHIV_DAZU) == 0 || strcmp(befehl, BEF_ARCHIV_ZU) == 0 || strcmp(befehl, BEF_ARCHIV_WEG) == 0 || strcmp(befehl, BEF_ARCHIV_HOLEN) == 0)
    {   /* NEU 1.9 (Härtetest .102 19.12.2026): beim Sichern private Dateien einmal als Besitzer lesen - derselbe Weg wie beim Nachschauen
         * (als_besitzer_oeffnen: nur besitzer_erlaubt, nie Verknüpfungen, nie root), nur lesend und nur für diesen einen Befehl */
        g_sich_dz = d; zugriff_sicherung_als_besitzer = strcmp(befehl, BEF_SICHERN_DATEI) == 0 || strcmp(befehl, BEF_ARCHIV_DAZU) == 0 || strcmp(befehl, BEF_SHA_FRAGE) == 0 ? sich_als_besitzer : NULL;   /* Prüfung 706 P3-2: SHA? auch */
        zugriff_sicherung_stat_als_besitzer = strcmp(befehl, BEF_STAT_FRAGE) == 0 || strcmp(befehl, BEF_SICHERN_DATEI) == 0 || strcmp(befehl, BEF_ARCHIV_DAZU) == 0 ? sich_stat_als_besitzer : NULL;   /* Prüfung 705 P2-1 */
        antwort r = zugriff_sicherung_befehl(a, d->o.wurzel ? d->o.wurzel : "", befehl, pfad, !env(d, "SICH_OHNE_BESITZER"));
        zugriff_sicherung_als_besitzer = NULL; zugriff_sicherung_stat_als_besitzer = NULL; g_sich_dz = NULL;
        return r;
    }
    if (strncmp(befehl, BEF_PRIVAT, sizeof BEF_PRIVAT - 1) == 0) return d_privat(d, a, befehl);                 /* NEU 1.0.9 */
    if (strcmp(befehl, BEF_PLAYDEN_FRAGE) == 0) return d_playden_web(d, a, false);                 /* NEU 1.0.10 */
    if (strcmp(befehl, BEF_KACHEL_DB_FRAGE) == 0) {                                                /* NEU 1.0.10, ändert nichts */
        if (!kennung_gueltig(pfad)) return A(a, 550, "550 keine Titel-Kennung");
        return zugriff_kachel_db ? zugriff_kachel_db(a, pfad, true) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
    if (strcmp(befehl, BEF_LAEUFT_FRAGE) == 0 || strcmp(befehl, BEF_PS4MOUNT_FRAGE) == 0) return d_frage(d, a, befehl, pfad);   /* NEU 1.0.10 */
#ifdef KERN_LOESCHEN   /* der Weg der Löschschicht gibt es nur in Fassungen mit Löschen - nur dort wird nach dem Ort gefragt (Programme beenden) */
    if (strcmp(befehl, BEF_ORT_FRAGE) == 0) return d_ort_frage(d, a, pfad);                       /* NEU 1.1 (Codex-Prüfung 318), ändert nichts */
#else
    if (strcmp(befehl, BEF_ORT_FRAGE) == 0) return A(a, 502, "502 in dieser Fassung nicht eingebaut");   /* Codex-Prüfung 326: 502 = Fassung ohne Löschen (Simulation) */
#endif
    if (strcmp(befehl, BEF_UPDATE_FRAGE) == 0) {                                                   /* NEU 1.1, ändert nichts */
        if (!update_arg_ok(pfad)) return A(a, 550, "550 kein Update-Ordner");
        const char *t = env(d, "UPDATE");
        if (t) return update_test(d, a, t, pfad, true);
        return zugriff_update ? zugriff_update(a, pfad, true) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
    if (strcmp(befehl, BEF_EINGETRAGEN_FRAGE) == 0) {                                              /* NEU 1.1 (Codex-Prüfung 328), ändert nichts */
        if (!kennung_gueltig(pfad)) return A(a, 550, "550 keine Titel-Kennung");
        const char *t = env(d, "EINGETRAGEN");
        if (t) return !strcmp(t, "nein") ? A(a, 226, "226 weder im PS5-Menü noch in app.db") : !strcmp(t, "ja") ? A(a, 200, "200 Sony führt die Kennung")
                                         : A(a, 550, "550 nicht prüfbar");
        return zugriff_eingetragen ? zugriff_eingetragen(a, pfad) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
    if (strcmp(befehl, BEF_ZUSATZ_FRAGE) == 0) {                                                   /* NEU 1.0.10 (22:40), ändert nichts */
        if (!zusatz_arg_ok(pfad)) return A(a, 550, "550 keine Kennung eines Zusatzinhalts");
        const char *t = env(d, "ZUSATZ");
        if (t) return zusatz_test(d, a, t, pfad, true);
        return zugriff_zusatz ? zugriff_zusatz(a, pfad, true) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
#ifdef KERN_LOESCHEN
    if (strcmp(befehl, BEF_PLAYDEN_ENDE) == 0) return d_playden_web(d, a, true);              /* NEU 1.0.10 */
    if (strcmp(befehl, BEF_PLAYDEN_AUSTRAGEN) == 0) return d_playden_austragen(d, a, pfad, 0);   /* NEU 1.0.10 */
    if (strcmp(befehl, BEF_PLAYDEN_PRUEFEN) == 0) return d_playden_austragen(d, a, pfad, 1);   /* NEU 1.0.10: vor dem Löschen, ändert inhaltlich nichts (Schreibbeweis) */
    if (strcmp(befehl, BEF_PLAYDEN_PRUEFEN_FRAGE) == 0) return d_playden_austragen(d, a, pfad, 2);  /* NEU 1.0.10 (22:40): Testmodus - schreibt nichts */
    if (strcmp(befehl, BEF_SM_QUELLE_WEG) == 0) return d_sm_quelle_weg(d, a, pfad);            /* NEU 1.0.10 (22:40) */
    if (strcmp(befehl, BEF_PLAYDEN_PROBE) == 0) return d_playden_probe(d, a);                 /* NEU 1.0.10, nur lesen */
    if (strcmp(befehl, BEF_KACHEL_DB) == 0) {                                                 /* NEU 1.0.10 */
        if (!kennung_gueltig(pfad)) return A(a, 550, "550 keine Titel-Kennung");
        return zugriff_kachel_db ? zugriff_kachel_db(a, pfad, false) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
    if (strcmp(befehl, BEF_UPDATE) == 0) {                                                    /* NEU 1.1 */
        if (!update_arg_ok(pfad)) return A(a, 550, "550 kein Update-Ordner");
        const char *t = env(d, "UPDATE");
        if (t) return update_test(d, a, t, pfad, false);
        return zugriff_update ? zugriff_update(a, pfad, false) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
    if (strcmp(befehl, BEF_ZUSATZ) == 0) {                                                    /* NEU 1.0.10 (22:40) */
        if (!zusatz_arg_ok(pfad)) return A(a, 550, "550 keine Kennung eines Zusatzinhalts");
        const char *t = env(d, "ZUSATZ");
        if (t) return zusatz_test(d, a, t, pfad, false);
        return zugriff_zusatz ? zugriff_zusatz(a, pfad, false) : A(a, 502, "502 in dieser Fassung nicht eingebaut");
    }
#endif
#ifdef KERN_LOESCHEN
    if (!pfad) return A(a, 502, "502 no");
    if (zugriff_rechte_kaputt) return A(a, 550, "550 Rechte nicht zurueckgestellt - nichts veraendert");   /* NEU 1.0.9 */
    if (strcmp(befehl, BEF_RECHTE_BESITZER) == 0) return d_rechte_besitzer(d, a, pfad, false);   /* NEU 1.5 (#744/#751) */
    if (strcmp(befehl, BEF_RECHTE_BESITZER_ZURUECK) == 0) return d_rechte_besitzer(d, a, pfad, true);   /* Codex-Prüfung 601 (3) */
    /* NEU 1.0.9: Besitzer-Wechsel nur für DELE, RMD und RMDA mit einem Ziel im erlaubten Bereich - für die Dauer dieses Befehls */
    const char *v = norm(a, pfad);
    bool loesch = strcmp(befehl, BEF_DELE) == 0 || strcmp(befehl, BEF_RMD) == 0 || strcmp(befehl, BEF_RMDA) == 0;
    g_besitzer_frei = loesch && besitzer_erlaubt(v); g_dz = d; g_ziel = v;
    antwort erg = d_befehl_loeschen(d, a, befehl, pfad);
    g_besitzer_frei = false; g_dz = NULL; g_ziel = NULL;
    return erg;
#else
    (void)pfad;
    return A(a, 550, "550 nicht eingebaut");
#endif
}
#ifdef KERN_LOESCHEN
/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40): private Ordner von Programmen auf der PS5 vollständig löschen. Der Wechsel je Einzelschritt
 * (bschritt mit Ordner-Verweisen, die als PS5 Cleanup geöffnet wurden) hat auf der PS5 nie funktioniert (12:46 RMDA steam-223850.kept,
 * 19:49 Lesen der Installationsliste) - zuverlässig ist dort nur der Weg des Nachschauens: alles in EINEM Durchgang als Besitzer dessen,
 * was den Weg versperrt, über den Pfad und ohne Verknüpfung geöffnet (wie pl_machen für Playdens Listen). Scheitert DELE, RMD oder RMDA
 * an fehlenden Rechten, wird der ganze Befehl genau so einmal wiederholt: Weg zum Ziel (eltern_oeffnen: ohne Verknüpfung, keine Einbindung),
 * dann wie bisher (RMDA: erst den ganzen Baum prüfen, dann löschen) - innerhalb des Durchgangs ohne weiteren Wechsel. Vorher (als Besitzer)
 * der Blick auf den Weg vom Ordner des Programms bis zum Ziel (weg_ansehen: keine Verknüpfung), und das geöffnete Ziel muss genau das dort
 * gesehene sein (Gerät, Knoten) - so geht es auch für den Ordner des Programms selbst (Codex-Prüfung 172 (3): der Rahmen auf den Ordner
 * darüber lag außerhalb des erlaubten Bereichs). Gilt nur, wo der Wechsel ohnehin erlaubt ist (besitzer_erlaubt). */
/* art: 0 DELE, 1 RMD, 2 RMDA, 3 nur prüfen (wie RMDA ohne Löschen), 4 nur leeren (wie RMDA, der Ordner selbst bleibt) - 3 und 4 NEU 13.11.2026.
 * soll (darf NULL sein): so muss das Ziel aussehen (Gerät, Knoten - wie beim Prüfen gesehen); e_soll: so der Ordner darüber (Codex-Prüfung
 * 180 (1): ein Pfad allein reicht nicht, zwischen Prüfen und Löschen kann getauscht werden). leer: Inhalt weg, nur der Ordner selbst nicht
 * (fehlende Rechte im Ordner darüber) - ziel_dev/ino: das gelöschte Ziel (für das Entfernen danach ohne Wechsel). */
typedef struct { dz *d; arena *a; const char *v; int art; int fehler; const struct stat *soll; bool e_soll; dev_t e_dev; ino_t e_ino;
                 bool leer; dev_t ziel_dev; ino_t ziel_ino; int weg_n; bool art1_geprueft; } privat_weg_job;
static bool privat_weg_tu(void *c)
{
    privat_weg_job *j = c;
    bool frei = g_besitzer_frei; g_besitzer_frei = false;   /* schon als Besitzer: kein Wechsel im Wechsel */
    const char *bl = NULL; int r = -1;
    errno = 0;
    weg_kette kv;
    g_link_am_ende = j->art == 0;
    bool gesehen = weg_ansehen(j->d, j->a, j->v, &kv);
    g_link_am_ende = false;
    if (!gesehen) schritt("als Besitzer: Weg ansehen (%d Teile): %s", kv.n, strerror(errno));
    int pfd = gesehen ? eltern_oeffnen(j->d, j->a, j->v, &bl) : -1;
    if (gesehen && pfd < 0) schritt("als Besitzer: Weg öffnen: %s", strerror(errno));
    if (pfd >= 0) {
        struct stat st;
        if (fstatat(pfd, bl, &st, AT_SYMLINK_NOFOLLOW) != 0) { SCHRITT_FEHLER("als Besitzer: Ziel ansehen", bl); }
        else if (kv.n < 1 || st.st_dev != kv.dev[kv.n - 1] || st.st_ino != kv.ino[kv.n - 1]) {   /* inzwischen getauscht */
            schritt("als Besitzer: Ziel anders als auf dem Weg gesehen: Gerät %lu/%lu, Knoten %lu/%lu (%d Teile)", (unsigned long)(kv.n ? kv.dev[kv.n - 1] : 0), (unsigned long)st.st_dev,
                    (unsigned long)(kv.n ? kv.ino[kv.n - 1] : 0), (unsigned long)st.st_ino, kv.n);
            errno = EAGAIN; }
        else if (j->soll && (st.st_dev != j->soll->st_dev || st.st_ino != j->soll->st_ino)) {   /* Codex-Prüfung 180 (1) */
            schritt("als Besitzer: Ziel anders als beim Prüfen gesehen: Gerät %lu/%lu, Knoten %lu/%lu", (unsigned long)j->soll->st_dev, (unsigned long)st.st_dev,
                    (unsigned long)j->soll->st_ino, (unsigned long)st.st_ino);
            errno = EAGAIN; }
        else if (j->e_soll && (fstat(pfd, &st) != 0 || st.st_dev != j->e_dev || st.st_ino != j->e_ino)) {   /* Codex-Prüfung 180 (1) */
            schritt("als Besitzer: Ordner darüber anders als beim Prüfen gesehen");
            errno = EAGAIN; }
        else {
            j->ziel_dev = kv.dev[kv.n - 1]; j->ziel_ino = kv.ino[kv.n - 1];
            if (fstatat(pfd, bl, &st, AT_SYMLINK_NOFOLLOW) != 0) { SCHRITT_FEHLER("als Besitzer: Ziel ansehen", bl); }   /* st wieder das Ziel */
            else if (st.st_dev != j->ziel_dev || st.st_ino != j->ziel_ino) { schritt("als Besitzer: Ziel inzwischen getauscht"); errno = EAGAIN; }   /* Codex-Prüfung 181 (1) */
            else if (j->art == 2 || j->art == 3 || j->art == 4) {   /* Codex-Prüfung 173 (3): genau das gesehene Ziel öffnen und löschen - nicht erneut nach dem Namen suchen */
                int fd = openat(pfd, bl, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
                /* NEU 1.5 (Rückmeldungen #744/#751, PS5-Test 04.12.2026 mit Testordnern PPSA99746/PPSA99754): ein privater Ordner, den nicht
                 * einmal sein Besitzer öffnen darf (Rechte 000) - als Besitzer sind wir hier dieser Benutzer: die Rechte des Besitzers an
                 * genau dem eben gesehenen Ordner (st, ohne Verknüpfung) freigeben und noch einmal öffnen. Wie #454 (Punkt 6): der Ordner liegt
                 * in dem, was gelöscht wird. Alle Prüfungen danach (derselbe Ordner, Einbindung) bleiben gleich.
                 * Codex-Prüfung 601 (1)/(2): vorher keine Einbindung (Einhängeliste, Gerät wie der Ordner darüber - ein eingehängter fremder
                 * Ordner wird nie verändert), danach noch derselbe Ordner (sonst nicht öffnen); bleibt er am Ende stehen (Fehler, nur
                 * prüfen, nur leeren), bekommt er seine alten Rechte zurück. */
                mode_t frei_alt = 0; bool frei_gemacht = false;
                if (fd < 0 && rechte_fehler(errno) && S_ISDIR(st.st_mode) && st.st_uid == geteuid() && (st.st_mode & 0700) != 0700) {
                    int e0 = errno; struct stat sp, s2;
                    if (fstat(pfd, &sp) != 0 || sp.st_dev != st.st_dev || ist_einhaengepunkt(j->d, j->v, echt(j->d, j->a, j->v)) != 0) {
                        schritt("als Besitzer: %s ist eingehängt oder nicht prüfbar - Rechte nicht freigegeben", bl); errno = EXDEV; }
                    else if (fchmodat(pfd, bl, (st.st_mode & 07777) | 0700, AT_SYMLINK_NOFOLLOW) != 0) errno = e0;
                    else {
                        frei_alt = st.st_mode & 07777; frei_gemacht = true;
                        if (fstatat(pfd, bl, &s2, AT_SYMLINK_NOFOLLOW) != 0 || s2.st_dev != st.st_dev || s2.st_ino != st.st_ino) {
                            schritt("als Besitzer: %s nach dem Freigeben anders als gesehen", bl); errno = EAGAIN; frei_gemacht = false; }
                        else fd = openat(pfd, bl, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
                    }
                }
                struct stat so;
                if (fd < 0) { SCHRITT_FEHLER("als Besitzer: Ziel öffnen", bl); }
                else if (fstat(fd, &so) != 0) { SCHRITT_FEHLER("als Besitzer: Ziel geöffnet, Angaben nicht lesbar", bl); close(fd); errno = EAGAIN; }   /* wie bisher: EAGAIN */
                else if (so.st_dev != kv.dev[kv.n - 1] || so.st_ino != kv.ino[kv.n - 1]) {
                    schritt("als Besitzer: Ziel geöffnet, aber anders als gesehen: Gerät %lu/%lu, Knoten %lu/%lu", (unsigned long)kv.dev[kv.n - 1], (unsigned long)so.st_dev,
                            (unsigned long)kv.ino[kv.n - 1], (unsigned long)so.st_ino);
                    close(fd); errno = EAGAIN; }
                else {
                    int ein = einbindung(pfd, fd);
                    if (ein != 0) { close(fd); errno = ein > 0 ? EXDEV : errno; SCHRITT_FEHLER("als Besitzer: Einbindung", bl); }
                    else {
                        arena *ba = arena_neu();
                        g_steuer_datei_ok = steuer_bereich(j->v);   /* NEU 1.9 (#2308) */
                        const bool uo = g_unlesbar_ok; g_unlesbar_ok = false;   /* 2.0 (#3005): als Besitzer wie bisher */
                        int b = baum_pruefen(fd, ba, 0, NULL);
                        g_weg_n = 0;
                        if (b == 0 && j->art != 3) b = baum_loeschen(fd, ba, 0, NULL);
                        j->weg_n = g_weg_n; g_unlesbar_ok = uo;
                        int e2 = errno; arena_frei(ba); close(fd); errno = e2;
                        struct stat sz; int rs = 0;   /* Codex-Prüfung 181 (2): unmittelbar vor dem Entfernen nochmal: noch derselbe Ordner? */
                        /* NEU 1.1 (PS5-Test 16.11.2026 16:17, Playden-Spielstände steam-22380): direkt nach dem Leeren scheiterte das Ansehen des
                         * Ordners einmal ohne Grund ("No error"), im nächsten Lauf ging dasselbe in einem Schritt - darum bei einem Fehler ohne Grund
                         * bzw. Ein-/Ausgabefehler kurz nachversuchen (höchstens 5 x 0,2 s). Die Prüfung danach (derselbe Ordner) bleibt unverändert. */
                        if (b == 0 && j->art == 2)
                            for (int nv = 0; (rs = fstatat(pfd, bl, &sz, AT_SYMLINK_NOFOLLOW)) != 0 && (errno == 0 || errno == EIO) && nv < 5; nv++) { errno = 0; usleep(200000); }
                        if (b == 0 && j->art == 2 && rs != 0) {   /* NEU 1.0.10 (PS5 12:25, Batman): echter Grund */
                            int fe = errno; SCHRITT_FEHLER("als Besitzer: geleerten Ordner ansehen", bl); b = -1; errno = fe ? fe : EIO; }
                        else if (b == 0 && j->art == 2 && (sz.st_dev != j->ziel_dev || sz.st_ino != j->ziel_ino)) {
                            schritt("als Besitzer: geleerter Ordner inzwischen getauscht: Gerät %lu/%lu, Knoten %lu/%lu", (unsigned long)j->ziel_dev, (unsigned long)sz.st_dev,
                                    (unsigned long)j->ziel_ino, (unsigned long)sz.st_ino);
                            b = -1; errno = EAGAIN; }
                        r = j->art == 3 || j->art == 4 ? b : b == 0 ? unlinkat(pfd, bl, AT_REMOVEDIR) : -1;   /* art 3: nur prüfen, 4: nur leeren */
                        if (j->art == 2 && b == 0 && r != 0) {
                            if (rechte_fehler(errno)) j->leer = true;   /* Inhalt weg - den leeren Ordner entfernt danach der Aufrufer ohne Wechsel */
                            SCHRITT_FEHLER("als Besitzer: leeren Ordner entfernen", bl);
                        }
                    }
                }
                /* NEU 1.5 (Codex-Prüfung 601 (1)/(3)): freigegeben, steht aber noch (Fehler, nur prüfen, nur leeren) - alte Rechte zurück,
                 * nur an genau diesem Ordner */
                if (frei_gemacht) {
                    int e3 = errno; struct stat s3;
                    if (fstatat(pfd, bl, &s3, AT_SYMLINK_NOFOLLOW) == 0 && s3.st_dev == st.st_dev && s3.st_ino == st.st_ino) { if (fchmodat(pfd, bl, frei_alt, AT_SYMLINK_NOFOLLOW) != 0) {} }
                    errno = e3;
                }
            }
            else if (j->art == 1) {
                j->art1_geprueft = true;   /* Codex-Prüfung 194: bis hier sind Weg, Ziel (soll) und Ordner darüber als Besitzer bestätigt */
                const char *tr = env(j->d, "ELTERN_ROOT");   /* Test (nur Testfassung): Ordner darüber gehört root - der Besitzer des Kinds darf nichts entfernen (Codex-Prüfung 193 (1)) */
                if (tr && !strcmp(tr, bl)) errno = EACCES;
                else if (S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode)) r = unlinkat(pfd, bl, AT_REMOVEDIR); else errno = ENOTDIR; }
            else { if (S_ISREG(st.st_mode) || S_ISLNK(st.st_mode)) r = unlinkat(pfd, bl, 0); else errno = EISDIR; }
        }
        int e = errno; close(pfd); errno = e;
    }
    j->fehler = r == 0 ? 0 : (errno ? errno : EIO);
    g_besitzer_frei = frei;
    errno = j->fehler;
    return r == 0;
}
/* 0 = gelöscht (art 3: geprüft, 4: geleert), -1 = nicht (errno). soll/eltern_fd (dürfen NULL/-1 sein): so sahen Ziel und Ordner darüber
 * beim Prüfen aus (Codex-Prüfung 180 (1)). */
static int privat_weg_x(dz *d, arena *a, const char *v, int art, const struct stat *soll, int eltern_fd)
{
    if (!zugriff_als_besitzer || zugriff_rechte_kaputt || !besitzer_erlaubt(v)) { errno = EACCES; return -1; }
    const char *sl = strrchr(v, '/');
    if (!sl || sl == v) { errno = EINVAL; return -1; }
    int pfd; const char *name, *ort; unsigned uid;
    g_link_am_ende = art == 0;
    g_soll_uid = soll && soll->st_uid != 0 ? (long)soll->st_uid : -1;
    bool bf = blockade_finden(d, a, v, &pfd, &name, &uid, &ort);
    g_soll_uid = -1;
    g_link_am_ende = false;
    if (!bf) { errno = EACCES; schritt("als Besitzer: keine Sperre auf dem Weg gefunden"); return -1; }
    privat_weg_job j = { d, a, v, art, -1, soll, false, 0, 0, false, 0, 0, 0 };   /* fehler -1: tu lief nicht (Wechsel nicht möglich) */
    struct stat es;
    if (eltern_fd >= 0 && fstat(eltern_fd, &es) == 0) { j.e_soll = true; j.e_dev = es.st_dev; j.e_ino = es.st_ino; }
    errno = 0;
    bool ok = false;
    /* Codex-Prüfung 180 (3)/(4): einen Eintrag (Datei, Verknüpfung, leeren Ordner) entfernen darf, wer den Ordner darüber besitzt - erst
     * als dieser, dann (Ordner mit Sticky-Bit) als Besitzer des Eintrags; wie bisher je Einzelschritt, jetzt in einem Durchgang */
    struct stat ps;
    if ((art == 0 || art == 1) && !strcmp(ort, v) && fstat(pfd, &ps) == 0 && ps.st_uid != 0 && ps.st_uid != uid) {
        unsigned u2 = (unsigned)ps.st_uid; const char *o2 = a_kopie_n(a, v, (size_t)(sl - v));
        if (besitzer_erlaubt(o2) && wechseln(pfd, name, u2, privat_weg_tu, &j)) { ok = true; uid = u2; ort = o2; }
        else if (j.fehler >= 0 && !rechte_fehler(j.fehler)) { int e = j.fehler; close(pfd); errno = e; return -1; }   /* gescheitert, aber nicht an Rechten */
        else { j.fehler = -1; }
    }
    if (!ok) ok = besitzer_erlaubt(ort) && wechseln(pfd, name, uid, privat_weg_tu, &j);
    g_art1_geprueft = j.art1_geprueft;
    if (!ok && j.fehler < 0) { schritt("als Besitzer: Wechsel auf Benutzer %u bei %s nicht möglich (%s)", uid, ort, errno ? strerror(errno) : "ohne Grund"); j.fehler = errno ? errno : EACCES; }
    int e = j.fehler ? j.fehler : errno;
    close(pfd);
    if (!ok && art == 2 && j.leer) {   /* Inhalt als Besitzer gelöscht, den leeren Ordner darf nur der Besitzer des Ordners darüber entfernen (Codex-Prüfung 180 (2)) */
        const char *bl2 = NULL; struct stat z;
        int p2 = eltern_oeffnen(d, a, v, &bl2);
        if (p2 >= 0) {
            /* NEU 1.0.10 (PS5 13:36): jeder Fehlschlag hier mit Schritt im Protokoll - nur Text, die Prüfungen sind unverändert */
            if (fstatat(p2, bl2, &z, AT_SYMLINK_NOFOLLOW) != 0) { e = errno ? errno : e; schritt_dazu("geleerten Ordner ansehen", bl2); }
            else if (!S_ISDIR(z.st_mode) || z.st_dev != j.ziel_dev || z.st_ino != j.ziel_ino) { e = errno ? errno : e; int e0 = errno; errno = EAGAIN; schritt_dazu("geleerter Ordner anders als gesehen", bl2); errno = e0; }
            else if (unlinkat(p2, bl2, AT_REMOVEDIR) == 0) ok = true;
            else { e = errno ? errno : e; schritt_dazu("geleerten Ordner entfernen", bl2); }
            close(p2);
        }
        else schritt_dazu("Ordner darüber öffnen für", v);
        if (!ok && rechte_fehler(e)) {   /* Codex-Prüfung 181 (3): Ordner darüber gehört einem anderen Benutzer - als dieser (art 1, nur derselbe Ordner) */
            struct stat zs; memset(&zs, 0, sizeof zs); zs.st_dev = j.ziel_dev; zs.st_ino = j.ziel_ino;
            if (privat_weg_x(d, a, v, 1, &zs, -1) == 0) { ok = true; uid = 0; }
            else { e = errno ? errno : e; schritt_dazu("als Besitzer des Ordners darüber entfernen", v); }
        }
        if (ok) g_schritt[0] = 0;
        if (ok && uid == 0) return 0;   /* art 1 hat sich selbst gemerkt */
    }
    if (!ok) { errno = e ? e : EACCES; return -1; }
    privat_merken(d, 'L', uid, ort, 1);
    if (art != 3 && !(art == 4 && j.weg_n == 0)) privat_merken(d, 'W', uid, g_ziel ? g_ziel : v, 1);   /* gezählt beim Ziel des Befehls; art 4 nur, wenn wirklich etwas entfernt wurde (Codex-Prüfung 182) */
    return 0;
}
/* NEU 1.5 (Rückmeldungen #744/#751, PS5-Test 04.12.2026 mit Testordnern PPSA99746 und PPSA99754): "SITE RECHTE-BESITZER <Ordner>" - ein
 * privater Ordner eines Programms, den nicht einmal sein Besitzer öffnen darf (Rechte 000), lässt sich weder lesen noch prüfen. Die
 * Schutzprüfung vor dem Löschen (kern_loeschen.c pruefung_ort) hielt ihn darum für geschützt - auf M.2 und USB blieb das ganze Spiel stehen
 * ("die Schutzprüfung lässt Sonys Deinstallation hier nicht zu", #751). Hier gibt sein Besitzer die eigenen Rechte daran frei (u+rwx, die
 * übrigen bleiben), danach prüft die Schutzprüfung ihn ganz normal (Sony-Kopien darin bleiben geschützt). Nur: im Ordner eines bekannten
 * Programms (besitzer_erlaubt), das Ziel selbst ist der versperrte Teil, gehört nicht root, ist ein Ordner, keine Verknüpfung auf dem
 * Weg (weg_ansehen), und es ist genau der eben gesehene Ordner (Gerät, Knoten). Nur in Fassungen mit Löschen, nur beim Löschen gerufen. */
/* Codex-Prüfung 601/602: freigegebene Ordner mit ihren alten Rechten - "SITE RECHTE-BESITZER-ZURUECK <Ordner>" stellt genau diese wieder her
 * (pruefung_ort gibt nur zum Prüfen frei und stellt gleich danach zurück; gelöscht wird später über den Besitzer-Weg wie sonst) */
#define RF_MAX 64
static struct { char pfad[600]; dev_t dev; ino_t ino; mode_t alt; unsigned uid; bool belegt; } g_rf[RF_MAX];
static pthread_mutex_t g_rf_m = PTHREAD_MUTEX_INITIALIZER;
typedef struct { dz *d; arena *a; const char *v; int fehler; bool geaendert; dev_t soll_dev; ino_t soll_ino; bool zurueck; mode_t zurueck_modus; mode_t alt; bool innen; } rechte_job;   /* innen: NEU 1.7 */
static bool rechte_besitzer_tu(void *c)
{
    rechte_job *j = c;
    bool frei = g_besitzer_frei; g_besitzer_frei = false;   /* schon als Besitzer: kein Wechsel im Wechsel */
    weg_kette kv; bool ok = false;
    errno = 0;
    if (!weg_ansehen(j->d, j->a, j->v, &kv)) schritt("Rechte als Besitzer: Weg ansehen (%d Teile): %s", kv.n, strerror(errno ? errno : EACCES));
    else {
        const char *bl = NULL;
        int pfd = eltern_oeffnen(j->d, j->a, j->v, &bl);
        if (pfd < 0) schritt("Rechte als Besitzer: Weg öffnen: %s", strerror(errno ? errno : EACCES));
        else {
            struct stat st, sp, s2;
            if (fstatat(pfd, bl, &st, AT_SYMLINK_NOFOLLOW) != 0) { SCHRITT_FEHLER("Rechte als Besitzer: Ziel ansehen", bl); }
            else if (kv.n < 1 || st.st_dev != kv.dev[kv.n - 1] || st.st_ino != kv.ino[kv.n - 1]) { errno = EAGAIN; schritt("Rechte als Besitzer: Ziel anders als auf dem Weg gesehen"); }
            /* NEU 1.7 (innen): root konnte das Ziel vorher nicht ansehen (es liegt in einem privaten Ordner) - beim Freigeben gilt, was der
             * Besitzer hier sieht (Weg ohne Verknüpfung, Gegenprobe Weg/Ziel oben); beim Zurückstellen muss es der gemerkte Ordner sein */
            else if ((!j->innen || j->zurueck) && (st.st_dev != j->soll_dev || st.st_ino != j->soll_ino)) { errno = EAGAIN; schritt("Rechte als Besitzer: Ziel anders als vor dem Wechsel gesehen"); }   /* Codex-Prüfung 601 (2), 602 (3) */
            else if (!S_ISDIR(st.st_mode) || S_ISLNK(st.st_mode)) { errno = ENOTDIR; schritt("Rechte als Besitzer: %s ist kein Ordner", bl); }
            else if (st.st_uid != geteuid()) { errno = EPERM; schritt("Rechte als Besitzer: %s gehört Benutzer %u, nicht %u", bl, (unsigned)st.st_uid, (unsigned)geteuid()); }
            else if (fstat(pfd, &sp) != 0 || sp.st_dev != st.st_dev || ist_einhaengepunkt(j->d, j->v, echt(j->d, j->a, j->v)) != 0) {   /* Codex-Prüfung 601 (1) */
                errno = EXDEV; schritt("Rechte als Besitzer: %s ist eingehängt oder nicht prüfbar - nicht verändert", bl); }
            else if (j->zurueck) {
                if ((st.st_mode & 07777) == j->zurueck_modus) ok = true;   /* schon so */
                else if ((st.st_mode & 07777) != (j->zurueck_modus | 0700)) { errno = EAGAIN; schritt("Rechte als Besitzer: %s inzwischen anders verändert - nicht zurückgestellt", bl); }
                else if (fchmodat(pfd, bl, j->zurueck_modus, AT_SYMLINK_NOFOLLOW) != 0) { SCHRITT_FEHLER("Rechte als Besitzer: zurückstellen", bl); }
                else { ok = true; j->geaendert = true; }
            }
            else if ((st.st_mode & 0700) == 0700) ok = true;   /* schon frei */
            else if (fchmodat(pfd, bl, (st.st_mode & 07777) | 0700, AT_SYMLINK_NOFOLLOW) != 0) { SCHRITT_FEHLER("Rechte als Besitzer: freigeben", bl); }
            else if (fstatat(pfd, bl, &s2, AT_SYMLINK_NOFOLLOW) != 0 || s2.st_dev != st.st_dev || s2.st_ino != st.st_ino) {
                errno = EAGAIN; schritt("Rechte als Besitzer: %s nach dem Freigeben anders als gesehen", bl); }
            else { ok = true; j->geaendert = true; j->alt = st.st_mode & 07777; if (j->innen) { j->soll_dev = st.st_dev; j->soll_ino = st.st_ino; } }
            int e = errno; close(pfd); errno = e;
        }
    }
    j->fehler = ok ? 0 : (errno ? errno : EACCES);
    g_besitzer_frei = frei;
    errno = j->fehler;
    return ok;
}
/* zurueck: die gemerkten alten Rechte von pfad wiederherstellen (nur, wenn pfad hier vorher freigegeben wurde) */
static antwort d_rechte_besitzer(dz *d, arena *a, const char *pfad, bool zurueck)
{
    if (!pfad) return A(a, 550, "550 kein Pfad");
    if (!zugriff_als_besitzer) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
    const char *v = norm(a, pfad);
    /* NEU 1.7 (#1189, Arbeitsweise F7 "kein stummer Abbruch"): jede Antwort nennt Rechte und Besitzer des Ziels, so wie root sie sieht -
     * bis 1.6 stand bei einer Ablehnung nur der Text ohne Rechte, und pruefung_ort schrieb ihn nicht einmal ins Protokoll */
    struct stat rs;
    const char *ri = lstat(echt(d, a, v), &rs) == 0 ? VERB(a, " [", rechte_text(a, &rs), "]") : a_fmt(a, " [Rechte nicht lesbar: %s]", strerror(errno));
    if (!besitzer_erlaubt(v)) return A(a, 550, VERB(a, "550 nicht im Ordner eines bekannten Programms - nicht veraendert", ri));
    rechte_job j = { d, a, v, -1, false, 0, 0, zurueck, 0, 0, false };
    unsigned zuid = 0; int zi = -1;
    if (!zurueck) {   /* Codex-Prüfung 603 (3): nur freigeben, wenn es sich danach auch zurückstellen lässt (Platz und Pfadlänge in g_rf) */
        bool platz = false;
        pthread_mutex_lock(&g_rf_m);
        for (int i = 0; i < RF_MAX && !platz; i++) if (!g_rf[i].belegt) platz = true;
        pthread_mutex_unlock(&g_rf_m);
        if (!platz || strlen(v) >= sizeof g_rf[0].pfad) return A(a, 550, VERB(a, "550 Pfad zu lang oder zu viele freigegebene Ordner - nicht veraendert", ri));
    }
    if (zurueck) {
        pthread_mutex_lock(&g_rf_m);
        for (int i = 0; i < RF_MAX && zi < 0; i++) if (g_rf[i].belegt && !strcmp(g_rf[i].pfad, v)) zi = i;
        if (zi >= 0) { j.soll_dev = g_rf[zi].dev; j.soll_ino = g_rf[zi].ino; j.zurueck_modus = g_rf[zi].alt; zuid = g_rf[zi].uid; }
        pthread_mutex_unlock(&g_rf_m);
        if (zi < 0) return A(a, 550, VERB(a, "550 hier nicht freigegeben - nichts zurueckzustellen", ri));
    }
    int pfd; const char *name, *ort; unsigned uid;
    g_schritt[0] = 0;
    if (!blockade_finden(d, a, v, &pfd, &name, &uid, &ort)) return A(a, 550, VERB(a, "550 Ziel nicht feststellbar - nicht veraendert", ri));
    /* NEU 1.7 (PS5-Test 08.12.2026, Testordner T8 /mnt/ext1/testprog_99778/save-r40/tief): liegt der 000-Ordner IN einem privaten Ordner
     * (0700, gleicher Besitzer), versperrt root schon dieser den Weg - bis 1.6 hieß das "nicht der private Ordner eines Programms", die
     * Prüfung blieb stumm stehen (Sicherheitsstopp auf M.2/USB). Jetzt geht der Besitzer selbst den Weg vom versperrten Ordner bis zum
     * Ziel (weg_ansehen: ohne Verknüpfung, mit Gegenprobe) - nur, wenn das Versperrte im erlaubten Bereich liegt und das Ziel darunter. */
    size_t lo = strlen(ort);
    bool innen = strcmp(ort, v) != 0 && uid != 0 && !strncmp(v, ort, lo) && v[lo] == '/' && besitzer_erlaubt(ort);
    struct stat st;
    if ((strcmp(ort, v) != 0 && !innen) || uid == 0 || fstatat(pfd, name, &st, AT_SYMLINK_NOFOLLOW) != 0 || (zurueck && uid != zuid)) {   /* versperrt ist etwas anderes, root, oder nicht ansehbar */
        close(pfd);
        return A(a, 550, VERB(a, "550 nicht der private Ordner eines Programms - nicht veraendert [", ort, a_fmt(a, ", Besitzer %u]", uid), ri));
    }
    j.innen = innen;
    if (!zurueck) { if (!innen) { j.soll_dev = st.st_dev; j.soll_ino = st.st_ino; } }   /* Codex-Prüfung 602 (3): so vor dem Wechsel gesehen */
    else if (!innen && (st.st_dev != j.soll_dev || st.st_ino != j.soll_ino)) { close(pfd); return A(a, 550, VERB(a, "550 inzwischen ein anderer Ordner - nicht zurueckgestellt", ri)); }
    bool ok = besitzer_erlaubt(ort) && wechseln(pfd, name, uid, rechte_besitzer_tu, &j);
    int e = j.fehler > 0 ? j.fehler : (errno ? errno : EACCES);
    close(pfd);
    if (!ok) return A(a, 550, VERB(a, "550 ", strerror(e), g_schritt[0] ? VERB(a, " [Schritt: ", g_schritt, "]") : (j.fehler < 0 ? a_fmt(a, " [Wechsel auf Benutzer %u nicht möglich]", uid) : ""), ri));
    pthread_mutex_lock(&g_rf_m);
    if (zurueck) g_rf[zi].belegt = false;
    else if (j.geaendert) {
        int frei_i = -1;
        for (int i = 0; i < RF_MAX && frei_i < 0; i++) if (!g_rf[i].belegt) frei_i = i;
        if (frei_i >= 0 && strlen(v) < sizeof g_rf[0].pfad) { snprintf(g_rf[frei_i].pfad, sizeof g_rf[0].pfad, "%s", v); g_rf[frei_i].dev = j.soll_dev; g_rf[frei_i].ino = j.soll_ino; g_rf[frei_i].alt = j.alt; g_rf[frei_i].uid = uid; g_rf[frei_i].belegt = true; }
    }
    pthread_mutex_unlock(&g_rf_m);
    if (zurueck) return A(a, 200, j.geaendert ? "200 zurueckgestellt" : "200 schon so");
    return A(a, 200, j.geaendert ? "200 freigegeben" : VERB(a, "200 schon frei", ri));
}
/* Ergebnis eines Lösch-Schritts: r == 0 -> 250; an fehlenden Rechten gescheitert -> einmal privat_weg; sonst 550 mit dem Grund (bzw. text) */
/* Codex-Prüfung 185 (P1): soll/eltern_fd = das Ziel und der Ordner darüber, wie der Befehl sie gesehen hat (NULL/-1 nur, wenn das Ziel
 * nicht einmal ansehbar war) - der zweite Versuch als Besitzer löscht nur genau dieses Ziel, nie einen inzwischen eingetauschten Ordner */
static antwort weg_antwort(dz *d, arena *a, const char *v, int art, int r, const char *text, const struct stat *soll, int eltern_fd)
{
    if (r == 0) return A(a, 250, "250 OK");
    int e = errno;
    const char *zuerst = g_schritt[0] ? a_kopie(a, g_schritt) : NULL;   /* NEU 1.0.10 (13.11.2026): woran der erste Versuch scheiterte */
    /* Codex-Prüfung 197 (1): keine Angabe gemerkt (z. B. DELE/RMD direkt gescheitert) - dann der Schritt selbst mit Pfad und Grund */
    if (!zuerst) zuerst = VERB(a, art == 0 ? "Löschen: Datei entfernen " : art == 1 ? "Löschen: leeren Ordner entfernen " : art == 2 ? "Löschen: Ordner samt Inhalt entfernen " : "Löschen ",
                               v, ": ", strerror(e ? e : EIO));
    if (g_besitzer_frei && rechte_fehler(e)) {
        g_schritt[0] = 0;
        if (privat_weg_x(d, a, v, art, soll, eltern_fd) == 0) return A(a, 250, "250 OK");
        e = errno;
        const char *dann = g_schritt[0] ? a_kopie(a, g_schritt) : "-";
        return A(a, 550, VERB(a, text ? text : VERB(a, "550 ", strerror(e ? e : EIO)), " [Schritt: zuerst ", zuerst ? zuerst : "-", "; dann ", dann, "]"));
    }
    if (zuerst) return A(a, 550, VERB(a, text ? text : VERB(a, "550 ", strerror(e ? e : EIO)), " [Schritt: ", zuerst, "]"));
    return A(a, 550, text ? text : VERB(a, "550 ", strerror(e ? e : EIO)));
}
/* Codex-Prüfung 198: abgelehnt ohne Löschversuch (falsche Art oder nicht ansehbar) - mit Schritt, Pfad und Grund */
static antwort ohne_versuch(arena *a, const char *text, const char *was, const char *v, bool hat, int hat_e, const char *art_text)
{
    antwort r = A(a, 550, VERB(a, text, " [Schritt: ", was, " ", v, ": ", hat ? art_text : strerror(hat_e ? hat_e : EIO), "]"));
    if (hat) r.art |= ANTW_FALSCHE_ART;   /* NEU 2.1 */
    return r;
}
static antwort d_befehl_loeschen(dz *d, arena *a, const char *befehl, const char *pfad)
{
    g_schritt[0] = 0;   /* NEU 1.0.10: Schritt-Angabe gilt je Befehl */
    const char *v = norm(a, pfad), *r = echt(d, a, v);
    const char *bl = NULL;
    int pfd = eltern_oeffnen(d, a, v, &bl);           /* NEU 1.1 (S4): Weg ohne Verknüpfungen */
    int art_weg = strcmp(befehl, BEF_DELE) == 0 ? 0 : strcmp(befehl, BEF_RMD) == 0 ? 1 : strcmp(befehl, BEF_RMDA) == 0 ? 2 : -1;
    /* NEU 1.0.10: schon der Weg ist versperrt (privater Ordner) - Löschbefehle einmal in einem Durchgang als Besitzer (privat_weg) */
    if (pfd < 0) {
        int e = errno;
        const char *fd0 = env(d, "FAILDEL"), *x0 = getenv("RMDA");
        bool test_aus = (fd0 && txt_beginnt(v, fd0)) || (art_weg == 2 && d->o.test_einspielungen && (!x0 || strcmp(x0, "1") != 0));
        if (art_weg < 0 || test_aus) return A(a, 550, VERB(a, "550 ", strerror(e)));
        errno = e;
        if (g_aufruf[0]) schritt("%s %s: %s [Aufruf: %s]", "Weg zum Ziel öffnen", v, strerror(e), g_aufruf);   /* NEU 1.1.1 */
        else SCHRITT_FEHLER("Weg zum Ziel öffnen", v);   /* Codex-Prüfung 197 (2): z. B. Verknüpfung auf dem Weg */
        errno = e;
        return weg_antwort(d, a, v, art_weg, -1, NULL, NULL, -1);
    }
    antwort erg = A(a, 502, "502 no");
    struct stat st;
    bool hat = bschritt(B_STAT, pfd, bl, 0, &st) == 0;   /* 1.0.9: bschritt (ohne Wechsel außer bei DELE/RMD/RMDA) */
    int hat_e = hat ? 0 : errno;                       /* NEU 1.0.10: warum nicht ansehbar (fehlende Rechte -> privat_weg) */
    if (strcmp(befehl, BEF_CHMOD_777) == 0) {
        if (!hat || (S_ISLNK(st.st_mode) && !da(r))) erg = A(a, 550, "550 no");
        else if (S_ISLNK(st.st_mode)) erg = A(a, 550, "550 Verknuepfung - nicht veraendert");   /* NEU 1.1: nie das Ziel ändern */
        else if (S_ISDIR(st.st_mode)) erg = ordner_chmod(a, pfd, bl, &st);
        else if (st.st_nlink > 1) erg = A(a, 550, "550 mehrfach verknuepft - nicht veraendert");   /* Codex-Prüfung 202 (5): die Rechte gälten auch für den anderen Namen */
        /* NEU 1.1 (Codex-Prüfung 26.10.2026): Datei mit AT_SYMLINK_NOFOLLOW - wird zwischen Prüfung und Änderung eine
         * Verknüpfung eingesetzt, wird höchstens die Verknüpfung selbst geändert (FreeBSD) bzw. abgelehnt (Linux),
         * nie ihr Ziel. Eine Datei kann keine Einbindung sein. */
        else if (fchmodat(pfd, bl, 0777, AT_SYMLINK_NOFOLLOW) != 0) erg = A(a, 550, VERB(a, "550 ", strerror(errno)));
        else erg = A(a, 200, "200 OK");
        close(pfd);
        return erg;
    }
    bool loesch = strcmp(befehl, BEF_DELE) == 0 || strcmp(befehl, BEF_RMD) == 0 || strcmp(befehl, BEF_RMDA) == 0;
    const char *fd = env(d, "FAILDEL");
    if (loesch && fd && txt_beginnt(v, fd)) erg = A(a, 550, "550 Permission denied");
    else if (strcmp(befehl, BEF_DELE) == 0) {
        if (fake(d, v)) erg = baum_weg_at(pfd, bl, NULL) != 0 ? A(a, 550, VERB(a, "550 ", strerror(errno))) : A(a, 250, "250 OK");
        else if (hat && (S_ISLNK(st.st_mode) || S_ISREG(st.st_mode))) erg = weg_antwort(d, a, v, 0, bschritt(B_WEG, pfd, bl, 0, NULL), NULL, &st, pfd);
        else if (!hat && rechte_fehler(hat_e)) { errno = hat_e; erg = weg_antwort(d, a, v, 0, -1, "550 no", NULL, -1); }   /* NEU 1.0.10: nicht einmal ansehbar */
        else erg = ohne_versuch(a, "550 no", "Löschen: Datei entfernen", v, hat, hat_e, "ist keine Datei");   /* Codex-Prüfung 198 */
    }
    else if (strcmp(befehl, BEF_RMD) == 0) {
        if (hat && S_ISDIR(st.st_mode)) erg = weg_antwort(d, a, v, 1, bschritt(B_WEG, pfd, bl, AT_REMOVEDIR, NULL), "550 Directory not empty", &st, pfd);
        else if (!hat && rechte_fehler(hat_e)) { errno = hat_e; erg = weg_antwort(d, a, v, 1, -1, "550 Directory not empty", NULL, -1); }   /* NEU 1.0.10 */
        else erg = ohne_versuch(a, "550 Directory not empty", "Löschen: leeren Ordner entfernen", v, hat, hat_e, "ist kein Ordner");   /* Codex-Prüfung 198 */
    }
    else if (strcmp(befehl, BEF_RMDA) == 0) {
        const char *x = getenv("RMDA");
        if (d->o.test_einspielungen && (!x || strcmp(x, "1") != 0)) erg = A(a, 502, "502 not implemented");
        else if (!hat) { errno = hat_e; erg = rechte_fehler(hat_e) ? weg_antwort(d, a, v, 2, -1, "550 no", NULL, -1) : ohne_versuch(a, "550 no", "Ziel ansehen", v, false, hat_e, NULL); }   /* NEU 1.0.10; Schritt: Codex-Prüfung 198 */
        else erg = weg_antwort(d, a, v, 2, baum_weg_at(pfd, bl, v), NULL, &st, pfd);
    }
    close(pfd);
    return erg;
}
#endif

/* ---------------------------------------------------------------- Test: Fake-ShadowMount (wie miniftp4.py) */
#ifdef KERN_LOESCHEN
static void *fake_sm(void *arg)
{
    dz *d = arg;
    char sm[4096], stop[4200], logd[4200];
    snprintf(sm, sizeof sm, "%s/user/data/shadowmount", d->o.wurzel);
    snprintf(stop, sizeof stop, "%s/STOP", sm);
    snprintf(logd, sizeof logd, "%s/debug.log", sm);
    const char *art = getenv("FAKESM");
    while (!d->sm_ende) {
        sleep(1);
        if (d->sm_ende) break;
        if (ist_datei(stop)) {
            unlink(stop); sleep(3);
            if (art && strcmp(art, "stumm") == 0) {
                char mp[4200]; snprintf(mp, sizeof mp, "%s/mnt/shadowmnt", d->o.wurzel);
                DIR *dir = opendir(mp);
                if (dir) {
                    struct dirent *de;
                    while ((de = readdir(dir))) {
                        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
                        char p[8400]; snprintf(p, sizeof p, "%s/%s", mp, de->d_name);
                        baum_weg(p); mkdir(p, 0777);
                    }
                    closedir(dir);
                }
            } else {
                FILE *f = fopen(logd, "a");
                if (f) { fputs("[12:00:00] [SHUTDOWN] cleanup complete for STOP file /data/shadowmount/STOP\n", f); fclose(f); }
            }
        }
    }
    return NULL;
}
#endif

static void d_schliessen(zugriff *z)
{
    dz *d = z->zustand;
    if (d->sm_laeuft) { d->sm_ende = true; pthread_join(d->sm, NULL); d->sm_laeuft = false; }
}
/* ---------------------------------------------------------------- NEU 2.0: Zeit der einzelnen Zugriffe (siehe zugriff.h, zugriff_messen) */
enum { ZM_ORDNER, ZM_ANFANG, ZM_STELLE, ZM_GANZ, ZM_SUCHE, ZM_STUECKE, ZM_BEFEHL, ZM_ARTEN };
#define ZM_ORTE 4
#define ZM_LAENGSTE 6
typedef struct { int art; double ms; char pfad[200]; long n; } zm_eintrag;   /* n: Einträge des Ordners (Durchsicht 29.12.2026, GitHub #12: riesiger Ordner oder langsames Laufwerk?) */
static pthread_mutex_t zm_m = PTHREAD_MUTEX_INITIALIZER;
static __thread bool zm_an;                 /* nur der Faden, der nachschaut */
static struct { long n; double ms; } zm_werte[ZM_ARTEN][ZM_ORTE];
static zm_eintrag zm_lang[ZM_LAENGSTE];
#define ZM_ZUGLEICH 16
static struct { int art; struct timespec t0; char pfad[200]; bool laeuft; } zm_jetzt[ZM_ZUGLEICH];   /* NEU 2.0 (28.12.2026): je Faden ein Platz, die Laufwerke werden zugleich gelesen */
static __thread int zm_platz = -1; static __thread long zm_n = 0;
static double zm_ms(const struct timespec *a, const struct timespec *b) { return (double)(b->tv_sec - a->tv_sec) * 1000.0 + (double)(b->tv_nsec - a->tv_nsec) / 1e6; }
static int zm_ort(const char *p) { return !strncmp(p, "/mnt/usb", 8) ? 3 : !strncmp(p, "/mnt/ext0", 9) ? 2 : !strncmp(p, "/mnt/ext1", 9) ? 1 : 0; }
static const char *zm_art_name(int art)
{
    switch (art) {
    case ZM_ORDNER:  return TP("Ordner lesen", "read folder");
    case ZM_ANFANG:  return TP("Dateianfang lesen", "read file start");
    case ZM_STELLE:  return TP("Stelle in einer Datei lesen", "read inside a file");
    case ZM_GANZ:    return TP("Datei lesen", "read file");
    case ZM_SUCHE:   return TP("Datei durchsuchen", "search file");
    case ZM_STUECKE: return TP("Datei stückweise lesen samt Auswertung", "read file in pieces incl. analysis");
    default:         return TP("Befehl", "command");
    }
}
/* Dateinamen auf USB-Laufwerken gehören dem Nutzer: davon nur das Laufwerk und die Endung (wie die Zeile "Nachschauen läuft seit ...") */
static void zm_pfad_text(int art, const char *p, char *aus, size_t n)
{
    const char *r = !strncmp(p, "/mnt/usb", 8) ? strchr(p + 8, '/') : NULL;
    if (!r || !r[1]) { snprintf(aus, n, "%s", p); return; }
    const char *b = strrchr(p, '/'), *e = b ? strrchr(b, '.') : NULL;
    /* Prüfung 762 P3-4, 763 P3-5: nur bekannte Endungen einer Datei - "Max.Mustermann" und "Brief.Anna" gaben sonst einen Teil des Namens preis */
    static const char *const ENDUNG[] = { ".exfat", ".ffpkg", ".ffpfs", ".ffpfsc", ".pfs", ".img", ".ufs", ".iso", ".pkg", ".elf", ".bin", ".exe", ".json", ".png", ".jpg", ".txt", ".zip", ".rar", ".7z", ".dat", ".xml", NULL };
    if (art == ZM_ORDNER || art == ZM_BEFEHL) e = NULL;
    { bool ja = false; for (int q = 0; e && ENDUNG[q] && !ja; q++) ja = !strcasecmp(e, ENDUNG[q]); if (!ja) e = NULL; }
    int tiefe = 0; for (const char *q = r; *q; q++) if (*q == '/') tiefe++;
    snprintf(aus, n, "%.*s/…%s%s", (int)(r - p), p, tiefe > 1 ? "/…" : "", e ? e : "");
}
void zugriff_pfad_kurz(const char *p, char *aus, size_t n) { zm_pfad_text(ZM_ORDNER, p ? p : "", aus, n); }   /* NEU 2.1: fürs Protokoll - auf einem USB-Laufwerk ohne eigene Ordner- und Dateinamen */
static void zm_los(int art, const char *p, struct timespec *t0)
{
    if (!zm_an) return;
    clock_gettime(CLOCK_MONOTONIC, t0);
    pthread_mutex_lock(&zm_m);
    zm_platz = -1; for (int i = 0; i < ZM_ZUGLEICH && zm_platz < 0; i++) if (!zm_jetzt[i].laeuft) zm_platz = i;
    if (zm_platz >= 0) { zm_jetzt[zm_platz].art = art; zm_jetzt[zm_platz].t0 = *t0; zm_jetzt[zm_platz].laeuft = true; snprintf(zm_jetzt[zm_platz].pfad, sizeof zm_jetzt[zm_platz].pfad, "%s", p ? p : ""); }
    pthread_mutex_unlock(&zm_m);
}
static void zm_fertig(int art, const char *p, const struct timespec *t0)
{
    if (!zm_an) return;
    struct timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms = zm_ms(t0, &t1);
    pthread_mutex_lock(&zm_m);
    if (zm_platz >= 0) { zm_jetzt[zm_platz].laeuft = false; zm_platz = -1; }
    zm_werte[art][zm_ort(p ? p : "")].n++; zm_werte[art][zm_ort(p ? p : "")].ms += ms;
    if (ms > zm_lang[ZM_LAENGSTE - 1].ms) {   /* einsortieren, der längste zuerst */
        int i = ZM_LAENGSTE - 1;
        while (i > 0 && zm_lang[i - 1].ms < ms) { zm_lang[i] = zm_lang[i - 1]; i--; }
        zm_lang[i].art = art; zm_lang[i].ms = ms; zm_lang[i].n = art == ZM_ORDNER ? zm_n : 0; snprintf(zm_lang[i].pfad, sizeof zm_lang[i].pfad, "%s", p ? p : "");
    }
    pthread_mutex_unlock(&zm_m);
}
void zugriff_messen(bool an)
{
    if (an) { pthread_mutex_lock(&zm_m); memset(zm_werte, 0, sizeof zm_werte); memset(zm_lang, 0, sizeof zm_lang); memset(zm_jetzt, 0, sizeof zm_jetzt); pthread_mutex_unlock(&zm_m); }
    zm_an = an;
}
bool zugriff_misst(void) { return zm_an; }
void zugriff_messen_mit(bool an) { zm_an = an; }
double zugriff_mess_summe(void)
{
    double s = 0;
    pthread_mutex_lock(&zm_m);
    for (int i = 0; i < ZM_ARTEN; i++) for (int o = 0; o < ZM_ORTE; o++) s += zm_werte[i][o].ms;
    pthread_mutex_unlock(&zm_m);
    return s;
}
bool zugriff_mess_zeile(int nr, char *aus, size_t n)
{
    if (!aus || !n) return false;
    aus[0] = 0;
    pthread_mutex_lock(&zm_m);
    bool da = false;
    if (nr == 0) {
        static const char *const OD[ZM_ORTE] = { "intern", "M.2", "Erweiterter Speicher", "USB" }, *const OE[ZM_ORTE] = { "internal", "M.2", "extended storage", "USB" };
        size_t l = (size_t)snprintf(aus, n, "%s", TP("Zeit: Zugriffe beim Nachschauen", "Time: storage access while scanning"));
        for (int o = 0; o < ZM_ORTE; o++) {
            bool kopf = false;
            for (int i = 0; i < ZM_ARTEN && l + 1 < n; i++) {
                if (zm_werte[i][o].n == 0) continue;
                if (!kopf) l += (size_t)snprintf(aus + l, n - l, " – %s: ", TP(OD[o], OE[o]));
                if (l + 1 < n) l += (size_t)snprintf(aus + l, n - l, "%s%s %ld × %.0f ms", kopf ? ", " : "", zm_art_name(i), zm_werte[i][o].n, zm_werte[i][o].ms);
                kopf = da = true;
            }
        }
        long gd = __atomic_load_n(&g_direkt, __ATOMIC_RELAXED), ge = __atomic_load_n(&g_einzeln, __ATOMIC_RELAXED);   /* NEU 2.1 (G1): greift der schnelle Weg auf dieser Konsole? */
        if (da && gd + ge > 0 && l + 1 < n) l += (size_t)snprintf(aus + l, n - l, TP(" – große USB-Ordner: %ld Einträge direkt, %ld einzeln", " – large USB folders: %ld entries directly, %ld one by one"), gd, ge);
        long ao = __atomic_load_n(&g_art_ok, __ATOMIC_RELAXED), af = __atomic_load_n(&g_art_falsch, __ATOMIC_RELAXED);
        if (da && ao && l + 1 < n) l += (size_t)snprintf(aus + l, n - l, TP(", davon %ld geprüft, %ld falsch", ", %ld of them checked, %ld wrong"), ao + af, af);
        if (da && af && l + 1 < n) l += (size_t)snprintf(aus + l, n - l, "%s", TP(" – große USB-Ordner: Art der Einträge stimmt nicht, wieder einzeln abgefragt", " – large USB folders: kind of the entries is wrong, asked one by one again"));
    } else if (nr <= ZM_LAENGSTE && zm_lang[nr - 1].ms >= 500.0) {   /* einzelne Zugriffe ab einer halben Sekunde */
        char p[260]; zm_pfad_text(zm_lang[nr - 1].art, zm_lang[nr - 1].pfad, p, sizeof p);
        char zn[48] = ""; if (zm_lang[nr - 1].n > 0) snprintf(zn, sizeof zn, TP(" (%ld Einträge)", " (%ld entries)"), zm_lang[nr - 1].n);
        snprintf(aus, n, "%s%s %s%s – %.0f ms", TP("Zeit: langer Zugriff: ", "Time: long access: "), zm_art_name(zm_lang[nr - 1].art), p, zn, zm_lang[nr - 1].ms);
        da = true;
    }
    pthread_mutex_unlock(&zm_m);
    return da;
}
void zugriff_mess_jetzt(char *aus, size_t n)
{
    if (!aus || !n) return;
    aus[0] = 0;
    struct timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1);
    pthread_mutex_lock(&zm_m);
    double ms = 0; int w = -1;   /* laufen mehrere: der, der am längsten dauert */
    for (int i = 0; i < ZM_ZUGLEICH; i++) if (zm_jetzt[i].laeuft && zm_ms(&zm_jetzt[i].t0, &t1) > ms) { ms = zm_ms(&zm_jetzt[i].t0, &t1); w = i; }
    if (w >= 0 && ms >= 2000.0) { char p[260]; zm_pfad_text(zm_jetzt[w].art, zm_jetzt[w].pfad, p, sizeof p); snprintf(aus, n, "%s %s, %.0f s", zm_art_name(zm_jetzt[w].art), p, ms / 1000.0); }
    pthread_mutex_unlock(&zm_m);
}
#define ZM(art, p, ruf) struct timespec zt = { 0, 0 }; zm_los(art, p, &zt); zugriff_wechsel_sperren(); antwort r = ruf; zugriff_wechsel_frei(); zm_fertig(art, p, &zt); return r
/* NEU 1.0.9: jede Frage hält die Lesesperre - ein Besitzer-Wechsel (Schreibsperre) fällt so nie mitten in andere Datei-Arbeit */
static antwort l_cwd(zugriff *z, arena *a, const char *p) { zm_n = 0; ZM(ZM_ORDNER, p, d_cwd(z, a, p)); }
static antwort l_liste(zugriff *z, arena *a, const char *p, kdliste *aus)
{
    struct timespec zt = { 0, 0 }; zm_los(ZM_ORDNER, p, &zt); zugriff_wechsel_sperren();
    antwort r = d_liste(z, a, p, aus); zugriff_wechsel_frei(); zm_n = aus->n > 2 ? aus->n - 2 : 0; zm_fertig(ZM_ORDNER, p, &zt); return r;
}
static antwort l_lies(zugriff *z, arena *a, const char *p, const unsigned char **d, size_t *n) { ZM(ZM_GANZ, p, d_lies(z, a, p, d, n)); }
static antwort l_schreibe(zugriff *z, arena *a, const char *p, const void *d, size_t n) { zugriff_wechsel_sperren(); antwort r = d_schreibe(z, a, p, d, n); zugriff_wechsel_frei(); return r; }
static antwort l_kopf(zugriff *z, arena *a, const char *p, size_t n, const unsigned char **d, size_t *len) { ZM(ZM_ANFANG, p, d_kopf(z, a, p, n, d, len)); }
static antwort l_enthaelt(zugriff *z, arena *a, const char *p, const void *m, size_t ml, bool *ja) { ZM(ZM_SUCHE, p, d_enthaelt(z, a, p, m, ml, ja)); }
static antwort l_stuecke(zugriff *z, arena *a, const char *p, size_t s, bool (*w)(void *c, const unsigned char *d, size_t n), void *c) { ZM(ZM_STUECKE, p, d_stuecke(z, a, p, s, w, c)); }
static antwort l_lies_ab(zugriff *z, arena *a, const char *p, long long ab, size_t n, unsigned char *ziel, size_t *len) { ZM(ZM_STELLE, p, d_lies_ab(z, a, p, ab, n, ziel, len)); }
static antwort l_befehl(zugriff *z, arena *a, const char *b, const char *p) { ZM(ZM_BEFEHL, p, d_befehl(z, a, b, p)); }

zugriff *zugriff_datei(const datei_optionen *o)
{
    zugriff *z = calloc(1, sizeof *z);
    dz *d = calloc(1, sizeof *d);
    d->o = *o;
    d->o.wurzel = strdup(o->wurzel ? o->wurzel : "");
    d->o.test_hier = o->test_hier ? strdup(o->test_hier) : NULL;
    pthread_mutex_init(&d->pv_m, NULL); d->pv_a = arena_neu();   /* NEU 1.0.9: private Orte */
    z->art = "datei";
    /* NEU 1.0.9: jede Frage über l_... (Lesesperre gegen den Besitzer-Wechsel) */
    z->cwd = l_cwd; z->liste = l_liste; z->lies = l_lies; z->kopf = l_kopf; z->enthaelt = l_enthaelt; z->schreibe = l_schreibe; z->befehl = l_befehl;
    z->stuecke = l_stuecke; z->parallel = true;
    z->lies_ab = l_lies_ab;   /* NEU 1.0.8 */
    z->schliessen = d_schliessen; z->zustand = d;
#ifdef KERN_LOESCHEN
    if (o->test_einspielungen) {
        const char *f = getenv("FAKESM");
        if (f && (strcmp(f, "1") == 0 || strcmp(f, "stumm") == 0)) {
            if (pthread_create(&d->sm, NULL, fake_sm, d) == 0) d->sm_laeuft = true;
        }
    }
#endif
    return z;
}
