/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * plattform_ps5.c - Konsole abfragen (nur lesen), Sprache, eigener Ort, Zugriff.
 * Modell nach PS5Upload (hw_info.c) / drakmor/ps5-hwinfo (GPL-3.0),
 * Laufwerks-Kopplung wie ps5info.c aus 1.0.5 (nach earthonion/ddd_status, GPL-3.0):
 * ein lesendes ioctl auf /dev/ddd. Die Kopplung wird nie verändert.
 * /system_ex: nur der eigene Startordner PSCL00002 wird bei der Selbstentfernung gelöscht (start/startordner.h,
 * Freigabe da_Chris86 29.10.2026 21:23); sonst wird /system_ex nicht verändert (gelesen nur für die Einbindungs-Prüfung:
 * statfs, Ordnerliste von /system_ex/app, Liste der Einbindungen).
 */
#include "plattform.h"
#include "../kern/kern.h"   /* NEU 1.0.7: kern_geist_regel (Geisterkacheln) */
#include "../kern/ablauf.h"   /* NEU 1.9: ablauf_wach_halten (Konsole wach halten beim Sichern/Zurückholen) */
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>   /* NEU 1.0.10: strncasecmp (Playden-Antwort) */
#include <sys/ioctl.h>
#include <sys/param.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#include <sys/vmmeter.h>
#include <vm/vm_param.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "../../Quellcode/ps5info_antwort.h"
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include "../start/kstuff_ruhe.h"
#include "../start/startordner.h"   /* NEU 1.0.6: eigener Startordner PSCL00002 (Selbstentfernung) */
static int prog_laeuft(const char *name);   /* NEU 1.4, weiter unten */
static int quelle_eingebunden(arena *a, const char *pfad, const char **wo);   /* NEU 1.4 (#260/#276), weiter unten */
#include "../db/db_lesen.h"     /* NEU 1.0.7: Reste ohne Kachel - Kennung in app.db? (nur lesen) */
#ifdef KERN_LOESCHEN
#include "spielstand_db.h"          /* NEU 1.0.7: auch appinfo_zusatz_reparieren (kaputte Zusatzinhalt-Angaben) */
#endif

int sceKernelGetHwModelName(char *out);
typedef struct { uint64_t size; char text[0x1C]; uint32_t version; } SwVersion;
int sceKernelGetProsperoSystemSwVersion(SwVersion *v);
int sceSystemServiceHideSplashScreen(void);
int sceSystemServiceLoadExec(const char *pfad, const char **argv);
int sceSystemServiceParamGetInt(int id, int *wert);
#define SCE_SYSTEM_SERVICE_PARAM_ID_LANG 1
#define SPRACHE_DEUTSCH 4

#define DDD_STATUS_IOCTL 0xC0284406UL
typedef struct { uint8_t vorlauf[4]; int32_t ein_laenge; uint8_t *ein_puffer; int32_t aus_laenge; uint8_t *aus_puffer; uint32_t status; uint32_t nachlauf; } ddd_abfrage_t;

/* NEU 1.0.7 (da_Chris86 31.10.2026 19:28): Protokoll-Datei auf dem USB-Stick - der Hintergrundteil hängt bei der Selbstentfernung
 * seine Schlusszeilen dort an (Pfad geht mit dem Auftrag mit, siehe selbst_uebergeben) */
extern int (*kern_ps4_sony_eingetragen)(const char *id);   /* NEU 1.0.7: kern/kern_ps4.c */
/* NEU 2.0 (Arbeitsplan Punkt 9 d): Name eines Kontos über Sonys Benutzerdienst - geht auch für nicht angemeldete Konten (Test auf der .24,
 * FW 14.42, 25.12.2026: alle drei Namen). Nur lesen, nur für die Anzeige, nie ins Protokoll oder Kernel-Log. Je Konto einmal gefragt. */
int sceUserServiceInitialize(void *p);
int sceUserServiceGetUserName(int32_t uid, char *name, size_t size);
static pthread_mutex_t konto_m = PTHREAD_MUTEX_INITIALIZER;
/* E-2912-09: eigene Zeile fürs Kernel-Protokoll, die nicht über ui_log läuft - derselbe Filter (nie aus dem Absturzmelder: er sperrt und holt Speicher) */
static void klog_zeile(const char *t) { char *o = kern_ohne_identitaet(t); klog_printf("PS5 Cleanup: %s\n", o ? o : t ? t : ""); free(o); }
static const char *konto_name(const char *konto)
{
    static char kk[64][12], nn[64][24]; static int n = 0, us = 0;
    if (!konto || strlen(konto) != 8) return NULL;
    char *end; unsigned long v = strtoul(konto, &end, 16);
    if (*end) return NULL;
    const char *r = NULL;
    pthread_mutex_lock(&konto_m);
    for (int i = 0; i < n && !r; i++) if (!strcmp(kk[i], konto)) r = nn[i];
    if (!r) {
        int x = n; if (n == 64) for (x = 63; x > 0 && nn[x][0]; x--) { }   /* voll: eine Nummer ohne Konto macht Platz (Prüfung 781 P3-2) */
        if (!us) { sceUserServiceInitialize(NULL); us = 1; }   /* "läuft schon" ist kein Fehler */
        char b[64]; memset(b, 0, sizeof b);
        if (sceUserServiceGetUserName((int32_t)v, b, 17) != 0) b[0] = 0;
        for (char *c = b; *c; c++) if ((unsigned char)*c < 0x20 || *c == 0x7F) *c = '?';
        kern_id_geheim(b, "[…]");   /* E-2912-09: Netz, falls doch einmal ein Text vom Bildschirm ins Protokoll geht; ohne "Kontoname", sonst verriete "Mad […]" ihn (781 P3-4) */
        snprintf(kk[x], sizeof kk[x], "%s", konto); snprintf(nn[x], sizeof nn[x], "%s", b);
        r = nn[x]; if (x == n) n++;
    }
    pthread_mutex_unlock(&konto_m);
    return r && r[0] ? r : NULL;
}
/* E-2912-09 (29.12.2026): Account-ID eines Kontos über denselben Dienst - geht auch für nicht angemeldete Konten (.44, 14.42: alle drei gleich wie in
 * PS5Upload). Nur lesen, PS5 Cleanup ändert sie nie. Nur für die Sicherung und den Bildschirm, nie ins Protokoll oder Kernel-Log. Nicht gemerkt: sie
 * lässt sich mit anderen Programmen ändern, während PS5 Cleanup läuft */
int sceUserServiceGetNpAccountId(int32_t uid, uint64_t *id);
static const char *konto_kennung(arena *a, const char *konto)
{
    if (!konto || strlen(konto) != 8 || !konto_name(konto)) return NULL;   /* konto_name startet den Dienst; ohne Namen gibt es das Konto hier nicht */
    char *end; unsigned long v = strtoul(konto, &end, 16); uint64_t id[2] = { 0, 0 };
    if (*end || sceUserServiceGetNpAccountId((int32_t)v, id) != 0 || !id[0]) return NULL;
    const char *h = a_fmt(a, "%016llx", (unsigned long long)id[0]);
    kern_id_geheim(h, "[Account-ID]"); kern_id_geheim(kern_konto_fernspiel(a, h), "[Account-ID]");
    return h;
}
static char prot_stick[200];
/* NEU 1.9 (Konsolentest .102 19.12.2026 19:41: nach dem Wecken übers Netz ging die PS5 nach 5 Minuten mitten im Sichern in den Ruhemodus):
 * wie ein Spiel, das läuft - Sonys "noch aktiv"-Meldung (sceSystemServicePowerTick), vom Kern alle 15 s während Sichern/Zurückholen */
int sceSystemServicePowerTick(void);
void plattform_wach_halten(const char *wer)
{
    static int zuletzt = 1;   /* 1 = noch nichts gemeldet */
    int r = sceSystemServicePowerTick();
    if (zuletzt == 1 || (r != 0 && r != zuletzt)) klog_printf("PS5 Cleanup: Wachhalten (%s): PowerTick %d\n", wer, r);
    zuletzt = r;
}
static void wach_halten(void) { plattform_wach_halten("Hintergrund"); }
void (*plattform_meldung)(const char *t) = NULL;   /* NEU 1.0.7: Zeile ins Protokoll der Oberfläche (setzt app.c) */
volatile long plattform_sony_warte_ende = 0;   /* NEU 1.4: siehe plattform.h */
volatile int plattform_sony_versuch = 0;
extern int kern_zaehl_faeden;   /* NEU 1.9 (21.12.2026): kern_loeschen.c - Größen mit mehreren Fäden zählen */
__attribute__((constructor)) static void zaehl_faeden_setzen(void) { kern_zaehl_faeden = 4; }
extern char kern_merkliste[200];   /* NEU 1.9 (21.12.2026): kern_suche.c - Merkliste fürs Programmlesen neben dem Protokoll auf dem USB-Laufwerk */
void plattform_protokoll_stick_setzen(const char *pfad)
{
    snprintf(prot_stick, sizeof prot_stick, "%s", pfad ? pfad : "");
    const char *s = pfad ? strrchr(pfad, '/') : NULL;
    if (s && !strncmp(pfad, "/mnt/usb", 8) && s - pfad < 100) snprintf(kern_merkliste, sizeof kern_merkliste, "%.*s/ps5cleanup_merkliste.txt", (int)(s - pfad), pfad);
}

/* NEU 1.0.7 (PS5-Testlauf 01.11.2026 20:13, da_Chris86 22:16 "die Kacheln sollen weg mit dem Tool"): Fehlt /system_ex/app/<id>,
 * meldet statfs auf der PS5 NICHT "gibt es nicht" (ENOENT) - alle 15 Apps/PS4-Spiele ohne Ordner dort blieben deshalb "unverändert",
 * alle 17 gelöschten Kacheln hatten einen Ordner dort. Dann zusätzlich nur LESEN: steht <id> nicht in der Ordnerliste von
 * /system_ex/app UND ist laut Liste aller Einbindungen (getmntinfo) an diesem Pfad nichts eingehängt -> 0 (nichts eingebunden).
 * Sonst bleibt es unklar (-1) und der genaue Grund (Antworten der PS5) kommt ins Protokoll. */
static int name_in_ordner(const char *ordner, const char *name, int *e)   /* 1 = steht drin, 0 = nicht, -1 = Liste nicht lesbar */
{
    *e = 0;
    DIR *d = opendir(ordner);
    if (!d) { *e = errno; return -1; }
    int r = 0;
    struct dirent *de;
    errno = 0;
    while (r == 0 && (de = readdir(d)) != NULL) if (!strcmp(de->d_name, name)) r = 1;
    if (r == 0 && errno) { *e = errno; r = -1; }
    closedir(d);
    return r;
}
static int pfad_eingehaengt(const char *p, int *e)   /* 1 = an genau diesem Pfad ist etwas eingehängt, 0 = nein, -1 = nicht lesbar */
{
    *e = 0;
    struct statfs *m = NULL;
    errno = 0;
    int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) { *e = errno; return -1; }
    for (int i = 0; i < n; i++) if (!strcmp(m[i].f_mntonname, p)) return 1;
    return 0;
}
static int einbindung_ohne_statfs(const char *id, const char *p, int e1)
{
    if (e1 == ENOENT) return 0;
    int e2 = 0, e3 = 0;
    int liste = name_in_ordner("/system_ex/app", id, &e2);
    int ein = liste == 0 ? pfad_eingehaengt(p, &e3) : -1;
    if (liste == 0 && ein == 0) {
        klog_printf("PS5 Cleanup: Kachel %s: %s gibt es nicht (statfs: %s), nichts eingehängt\n", id, p, strerror(e1));
        return 0;
    }
    static char zuletzt[16];
    if (strcmp(zuletzt, id)) {   /* je Kennung nur einmal ins Protokoll */
        snprintf(zuletzt, sizeof zuletzt, "%s", id);
        char t[320];
        snprintf(t, sizeof t, "Kachel %s: Einbindung nicht feststellbar - statfs: %s, Ordnerliste: %s, Einbindungsliste: %s", id, strerror(e1),
                 liste == 1 ? "Ordner da" : liste == 0 ? "nicht drin" : strerror(e2),
                 ein == 1 ? "eingehängt" : ein == 0 ? "nichts" : liste == 0 ? strerror(e3) : "nicht gefragt");
        if (plattform_meldung) plattform_meldung(t); else klog_printf("PS5 Cleanup: %s\n", t);
    }
    return -1;
}
/* NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 4): ist /system_ex/app/<id> ein eigener Einhängepunkt? Nur lesen (statfs).
 * 1 = ja (fstyp/quelle), 0 = nein (kein Ordner oder kein Einhängepunkt), -1 = nicht feststellbar. In allen Fassungen. */
static int einbindung_abfragen(arena *a, const char *id, const char **fstyp, const char **quelle)
{
    *fstyp = NULL; *quelle = NULL;
    if (!id || strlen(id) != 9) return -1;
    char p[64]; snprintf(p, sizeof p, "/system_ex/app/%s", id);
    struct statfs s;
    if (statfs(p, &s) != 0) return einbindung_ohne_statfs(id, p, errno);   /* NEU 1.0.7 (Testlauf 01.11.2026) */
    if (strcmp(s.f_mntonname, p) != 0) return 0;
    *fstyp = a_kopie(a, s.f_fstypename); *quelle = a_kopie(a, s.f_mntfromname);
    return 1;
}

static sigjmp_buf g_jb;
static void bei_fehler(int sig) { (void)sig; siglongjmp(g_jb, 1); }

/* NEU 1.0.6 (da_Chris86 28.10.2026): Kacheln über Sonys Deinstallations-Dienst entfernen (wie das PS5-Menü).
 * Vorbild (nur Vorgehen): ps5-payload-dev/ftpsrv install-ps5.c, ShadowMountPlus docs/api.md - Sony nimmt den Auftrag an
 * und löscht danach im Hintergrund (der Kern wartet, bis der App-Ordner weg ist).
 * Nie für den eigenen Startordner PSCL00002: darin läuft die Oberfläche gerade selbst (start/start_hbldr.c). */
/* NEU 1.3 (Rückmeldungen 66/68, 20.11.2026): Antworttexte in der Sprache der Oberfläche - bis 1.2 standen sie auch im englischen
 * Protokoll auf Deutsch. Entscheidungen hängen nie am Text (Merkmale ANTW_...); die Rückmelde-Kürzel erkennt der Kern in beiden
 * Sprachen (kern_loeschen.c GRUENDE). */
#define SA(de, en) (SP_EN ? (en) : (de))
static antwort sony_antwort(arena *a, int code, const char *t) { antwort r = { code, a_kopie(a, t), 0 }; return r; }
static antwort sony_antwort_art(arena *a, int code, const char *t, unsigned art) { antwort r = sony_antwort(a, code, t); r.art = art; return r; }   /* NEU 1.1 (zugriff.h ANTW_...) */
#ifdef KERN_LOESCHEN
int sceAppInstUtilInitialize(void);
int sceAppInstUtilAppUnInstall(const char *title_id);
int sceAppInstUtilAppExists(const char *title_id, int *exists);
int sceAppInstUtilAppInstallAll(void *reserved);   /* NEU 1.9: wie start/kachel.c */
/* NEU 1.0.10 (22:40): Zusatzinhalt austragen - Name = dir_name in addcont.db (ps4mount src/main.c ac_uninstall: erst der Name, dann die
 * content_id; Eintrag und Dateien weg, auf der PS5 bestätigt). Der PKG Manager ruft sie mit nur einem Wert auf - das ist falsch. */
int sceAppInstUtilAppUnInstallAddcont(const char *title_id, const char *addcont_name);
int sceAppInstUtilAppUnInstallPat(const char *title_id);
/* NEU 1.9 (Sichern und Wiederherstellen): PKG-App aus der Sicherung neu installieren. Aufbau wie etaHEN pkg-writeup.md (MetaInfo,
 * SceAppInstallPkgInfo, PlayGoInfo; der Rest von PlayGoInfo bleibt null); auf 13.60 mit der Kennung von Sonys Installationsdienst um
 * den Aufruf und ohne Statusabfragen (ps5upload include/authid.h PS5_SYSTEM_INSTALL_AUTHID, nasbridge-ps5 #13). */
typedef struct { const char *uri, *ex_uri, *playgo_scenario_id, *content_id, *content_name, *icon_url; } sony_pkg_meta;
typedef struct { char content_id[0x30]; int content_type; int content_platform; } sony_pkg_info;
#define SONY_PLAYGO_GROESSE (30 * 8 + 64 * 3 + 64 * 0x30 + 6480)
int sceAppInstUtilInstallByPackage(sony_pkg_meta *meta, sony_pkg_info *info, void *playgo);
#define SONY_INSTALL_AUTHID 0x4801000000000013ULL   /* NEU 1.1: Update eines Spiels (wie ps5upload register.c uninstall_patch) */
/* NEU 1.0.6 (da_Chris86 29.10.2026 21:25): Sonys Deinstallation mit der geprüften Kennung, Abschluss abwarten, danach prüfen,
 * ob der Menüeintrag wirklich weg ist (sceAppInstUtilAppExists). Der Aufruf läuft in einem eigenen Faden mit Zeitgrenze:
 * Beim Test 29.10.2026 19:32 (Spectrum Library SLIB00001, ohne App-Ordner) kam Sonys Dienst nie zurück - dann darf die
 * Oberfläche nicht hängen bleiben. Antwort 200 nur, wenn der Eintrag nachweislich ausgetragen ist. */
/* Codex-Hinweis 29.10.2026 22:11: JEDER Sony-Aufruf (Initialisierung, Statusabfrage, Deinstallation) läuft in einem eigenen
 * Faden mit Zeitgrenze - auch Initialisierung und Statusabfrage können unbegrenzt hängen. Hing einmal ein Aufruf, wird Sonys
 * Dienst in dieser Sitzung nicht mehr benutzt (sonst stapeln sich hängende Fäden). */
typedef struct { int art; char id[16]; char zweit[64]; volatile int fertig; int e; int da; char uri[300]; } sony_auftrag;   /* NEU 1.9: art 5 = PKG installieren (uri) */   /* art: 0 Init, 1 eingetragen?, 2 Deinstallation, 3 Zusatzinhalt (zweit = Name), 4 Update (NEU 1.1) */
/* NEU 1.1 (da_Chris86 15.11.2026 07:21 "Sonys eigener Dienst muss klappen"; Vorbild ps5upload payload/src/register.c unregister_title und
 * include/authid.h, GPL-3.0): Sonys Deinstallation läuft mit der Kennung von Sonys eigener Oberfläche (ShellCore) - wie das PS5-Menü, das
 * sie aus ShellCore heraus aufruft. Nur für genau diesen Aufruf; danach wird die eigene Kennung zurückgestellt und nachgeprüft (bis zu 3 Mal).
 * Bis 1.0.10 lief der Aufruf mit der Kennung, die die Oberfläche gerade hatte. */
#define SONY_SHELLCORE_AUTHID 0x3800000000000010ULL
static uint64_t sony_kennung_vorher2(uint64_t ziel)
{
    pid_t pid = getpid();
    uint64_t vor = kernel_get_ucred_authid(pid);
    if (vor != 0 && vor != ziel) kernel_set_ucred_authid(pid, ziel);   /* 0 = nicht lesbar: nichts ändern (wie ps5upload) */
    return vor;
}
static uint64_t sony_kennung_vorher(void) { return sony_kennung_vorher2(SONY_SHELLCORE_AUTHID); }
static bool sony_kennung_zurueck(uint64_t vor)   /* true = die eigene Kennung gilt wieder */
{
    pid_t pid = getpid();
    if (vor == 0) return true;
    for (int i = 0; i < 3 && kernel_get_ucred_authid(pid) != vor; i++) kernel_set_ucred_authid(pid, vor);
    if (kernel_get_ucred_authid(pid) == vor) return true;
    klog_printf("PS5 Cleanup: eigene Kennung nach Sonys Deinstallation nicht zurückgestellt (0x%016llx statt 0x%016llx)\n",
                (unsigned long long)kernel_get_ucred_authid(pid), (unsigned long long)vor);
    return false;
}
static void *sony_faden(void *x)
{
    sony_auftrag *a = x;
    if (a->art == 0) a->e = sceAppInstUtilInitialize();
    else if (a->art == 1) { int d = -1; a->e = sceAppInstUtilAppExists(a->id, &d); a->da = d; }
    else if (a->art == 5) {   /* NEU 1.9 */
        void *pg = calloc(1, SONY_PLAYGO_GROESSE + 4096);   /* etwas Reserve hinten, falls Sonys Aufbau länger ist */
        sony_pkg_info info; memset(&info, 0, sizeof info);
        sony_pkg_meta m = { a->uri, "", "", "", a->id, "" };
        a->e = pg ? sceAppInstUtilInstallByPackage(&m, &info, pg) : -1;
        free(pg);
    }
    else if (a->art == 6) {   /* NEU 1.9: zurückgeholte Tool-Kachel - Prüfung 712 P2-1: wie start/kachel.c erst einzeln (AppInstallTitleDir) */
        uint32_t h = 0; int (*td)(const char *, const char *, void *) = NULL;
        if (!kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &h)) td = (int (*)(const char *, const char *, void *))kernel_dynlib_resolve(-1, h, "Wudg3Xe3heE");
        a->da = td ? 1 : 0;
        a->e = td ? td(a->id, "/user/app/", NULL) : sceAppInstUtilAppInstallAll(NULL);
    }
    else a->e = a->art == 3 ? sceAppInstUtilAppUnInstallAddcont(a->id, a->zweit) : a->art == 4 ? sceAppInstUtilAppUnInstallPat(a->id) : sceAppInstUtilAppUnInstall(a->id);   /* Kennung: sony_rufe2 */
    a->fertig = 1;
    return NULL;
}
static void sony_warte(int ms) { struct timespec z = { ms / 1000, (long)(ms % 1000) * 1000000L }; nanosleep(&z, NULL); }
static int sony_gestoert = 0;
static uint64_t sony_kennung_alt, sony_kennung_beim;   /* NEU 1.5 (Punkt 24b): Kennung vor und während des letzten Sony-Auftrags */
/* 1 = fertig (*e, *da gesetzt), 0 = keine Antwort in ms (der Faden bleibt zurück, sein Auftrag wird nicht freigegeben) */
static int sony_rufe2(int art, const char *id, const char *zweit, int ms, int *e, int *da)
{
    if (sony_gestoert) return 0;
    sony_auftrag *au = calloc(1, sizeof *au);
    if (!au) { *e = -1; return 1; }
    au->art = art; snprintf(au->id, sizeof au->id, "%s", id ? id : ""); snprintf(au->zweit, sizeof au->zweit, "%s", zweit ? zweit : "");
    /* Codex-Prüfung 317 (P1/P2): die ShellCore-Kennung setzt und stellt der WARTENDE Faden zurück - auch wenn Sonys Aufruf hängt, gilt nach
     * der Zeitgrenze wieder die eigene Kennung. Klappt das Zurückstellen nicht: zugriff_rechte_kaputt (ab da verändert PS5 Cleanup nichts mehr,
     * der Kern hält mit Sicherheitsstopp an) und der Aufruf gilt als nicht beantwortet - nie "200 OK" mit fremder Kennung. */
    bool tausch = art == 2 || art == 3 || art == 4 || art == 5;
    if (art == 5) snprintf(au->uri, sizeof au->uri, "%s", zweit ? zweit : "");
    uint64_t vor = tausch ? (art == 5 ? sony_kennung_vorher2(SONY_INSTALL_AUTHID) : sony_kennung_vorher()) : 0;
    if (tausch) { sony_kennung_alt = vor; sony_kennung_beim = kernel_get_ucred_authid(getpid()); }   /* NEU 1.5 (Punkt 24b): fürs Protokoll bei einer Ablehnung */
    pthread_t th;
    if (pthread_create(&th, NULL, sony_faden, au)) { free(au); if (tausch && !sony_kennung_zurueck(vor)) { zugriff_rechte_kaputt = true; sony_gestoert = 1; return 0; } *e = -1; return 1; }
    pthread_detach(th);
    for (int i = 0; i < ms / 100 && !au->fertig; i++) sony_warte(100);
    if (tausch && !sony_kennung_zurueck(vor)) { zugriff_rechte_kaputt = true; sony_gestoert = 1; if (au->fertig) free(au); return 0; }
    if (!au->fertig) { sony_gestoert = 1; klog_printf("PS5 Cleanup: Sony-Aufruf %d (%s) - keine Antwort nach %d ms\n", art, au->id, ms); return 0; }
    *e = au->e; if (da) *da = au->da; free(au);
    return 1;
}
static int sony_rufe(int art, const char *id, int ms, int *e, int *da) { return sony_rufe2(art, id, NULL, ms, e, da); }
/* 1 = eingetragen, 0 = nicht eingetragen, -1 = nicht prüfbar, -2 = keine Antwort */
/* PS5-Test 29.10.2026 22:29 (FAKE00000): sceAppInstUtilAppExists schreibt nur EIN Byte (vorher -255 = ...FF01, nachher -256 =
 * ...FF00 bei Vorbelegung -1) - ausgewertet wird darum nur das unterste Byte; alles außer 0/1 gilt als "nicht prüfbar" */
static int sony_eingetragen(const char *id) { int e = 0, d = -1; if (!sony_rufe(1, id, 5000, &e, &d)) return -2; if (e) return -1; int b = d & 0xFF; return b == 1 ? 1 : (b == 0 ? 0 : -1); }
/* NEU 1.0.7 (da_Chris86 31.10.2026 19:56, Punkt 3): jeder Schritt der Deinstallation auch ins Protokoll der Oberfläche */
static void sony_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* NEU 1.3 (Meldung #30): ja/nein/nicht prüfbar in der Sprache der Oberfläche */
static const char *jn(int v) { return v == 1 ? (SP_EN ? "yes" : "ja") : v == 0 ? (SP_EN ? "no" : "nein") : (SP_EN ? "not checkable" : "nicht prüfbar"); }
static void sony_log(const char *fmt, ...)
{
    char t[1600];   /* 1.3: 400 -> 1600 (Meldung #87: Inhalt der Rest-Ordner ganz ins Protokoll) */ va_list v; va_start(v, fmt); vsnprintf(t, sizeof t, fmt, v); va_end(v);
    if (plattform_meldung) plattform_meldung(t);   /* geht über das Protokoll auch ins Kernel-Protokoll */
    else klog_zeile(t);
}
/* NEU 1.0.7 (da_Chris86 01.11.2026 23:19): der Spielordner, den die Kachel selbst nennt - erste Zeile von /user/app/<ID>/mount_img.lnk
 * bzw. mount.lnk, die nicht auf /mnt/shadowmnt zeigt (wie kern_suche.c sm_quelle). Nur lesen. NULL = keiner. */
static const char *eigene_spielquelle(arena *a, const char *id)
{
    const char *lnk[2] = { "mount_img.lnk", "mount.lnk" };
    for (int i = 0; i < 2; i++) {
        char p[96]; snprintf(p, sizeof p, "/user/app/%s/%s", id, lnk[i]);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        char z[1024]; const char *r = NULL;
        while (!r && fgets(z, sizeof z, f)) {
            size_t l = strlen(z); while (l && (z[l - 1] == '\n' || z[l - 1] == '\r' || z[l - 1] == ' ')) z[--l] = 0;
            const char *s = z; while (*s == ' ') s++;
            if (!*s || !strncmp(s, "/mnt/shadowmnt", 14)) continue;
            r = a_kopie(a, s);
        }
        fclose(f);
        if (r) return r;
    }
    /* NEU 1.3 (20.11.2026, Rückmeldung #70): Spiel im Kraken-Aufbau (Kraken Mount, TITAN CORE) - sein Zwischenspeicher
     * /data/<Programm>/caches/<Kennung> mit Stempel .done ("kind" pkg/folder, "source"). Genau einer, sonst keiner (nicht raten). */
    const char *treffer = NULL; int anz = 0;
    DIR *dd = opendir("/data");
    if (!dd) return NULL;
    struct dirent *de;
    while ((de = readdir(dd)) != NULL && anz < 2) {
        if (de->d_name[0] == '.' || strlen(de->d_name) > 64) continue;
        char st[200]; snprintf(st, sizeof st, "/data/%s/caches/%s/.done", de->d_name, id);
        struct stat s;
        if (lstat(st, &s) != 0 || !S_ISREG(s.st_mode) || s.st_size <= 0 || s.st_size > 65536) continue;
        FILE *f = fopen(st, "r");
        if (!f) continue;
        char b[4096]; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f);
        if (!strstr(b, "\"source\"") || !strstr(b, "\"kind\"") || (!strstr(b, "\"pkg\"") && !strstr(b, "\"folder\""))) continue;
        anz++; treffer = a_fmt(a, "/data/%s/caches/%s", de->d_name, id);
    }
    closedir(dd);
    return anz == 1 ? treffer : NULL;
}
/* NEU 1.0.7 (Punkt 3, eingeschränkt am 31.10.2026 21:50 Punkt 4): für PSUP00001 mit der nullfs-Einbindung von ps5upload
 * (/data/ps5upload/tile/PSUP00001 -> /system_ex/app/PSUP00001, Vorbild ps5upload register.c unregister_title, GPL-3.0) und
 * NEU 01.11.2026 23:19 für die Einbindung des eigenen Spielordners der Kachel (kstuff, Ordner-Spiele auf der M.2).
 * Vor dem Lösen wird die Regel erneut geprüft (kern_geist_regel) - jede andere Einbindung bleibt unangetastet.
 * unmount löst nur die Ansicht /system_ex/app/<ID> - der Spielordner selbst wird nicht angefasst.
 * 1 = gelöst, 0 = keine Einbindung (mehr), -1 = nicht gelöst / nicht erlaubt. */
static int titel_laeuft(const char *id);   /* weiter unten (Codex-Pruefung 163): ist die Sandbox des Titels eingehaengt? */
static int p4m_einbindungen_loesen(const char *id);   /* NEU 1.3, weiter unten */
static int titel_laeuft_rest(const char *id);   /* NEU 1.8 (#1736), weiter unten */
static int rest_geloest;   /* Prüfung 670 (3): wie viele Einbindungen titel_laeuft_rest zuletzt gelöst hat (für den Wortlaut der Antwort) */
/* Codex-Pruefung 277: gesetzt genau dort, wo wirklich etwas veraendert wurde */
static bool sony_g_loesen, sony_g_rep, sony_g_dateien;
/* NEU 1.3 (PS5-Test 21.11.2026 13:48): Einträge im App-Ordner zählen (nur lesen) - lehnt Sony ab, nachdem es schon Dateien gelöscht hat,
 * darf nie "unverändert, es wurde nichts gelöscht" dastehen. -1 = nicht lesbar */
/* Codex-Prüfung 528 (3): alle Einträge darunter (nicht nur die erste Ebene) - löscht Sony z. B. nur sce_sys/param.sfo und lehnt dann ab, bleibt
 * die Zahl der ersten Ebene gleich. Verknüpfungen werden nicht verfolgt; höchstens 8 Ebenen und APP_ZAEHL_MAX Einträge (dann zählt die Grenze). */
#define APP_ZAEHL_MAX 200000
static void app_zaehlen(const char *p, int tiefe, int *n)
{
    DIR *d = opendir(p); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && *n < APP_ZAEHL_MAX) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        (*n)++;
        if (tiefe >= 8) continue;
        char q[1024]; int l = snprintf(q, sizeof q, "%s/%s", p, e->d_name);
        if (l <= 0 || (size_t)l >= sizeof q) continue;
        struct stat st;
        if (lstat(q, &st) == 0 && S_ISDIR(st.st_mode)) app_zaehlen(q, tiefe + 1, n);
    }
    closedir(d);
}
/* NEU 1.4 (PS5-Test 29.11.2026): Bytes unter /user/app/<ID> (nur lesen, Verknüpfungen nicht verfolgt, höchstens 8 Ebenen und
 * APP_ZAEHL_MAX Einträge). Codex-Prüfung 574 (P2): -1 = Größe unbekannt (kein echter Ordner, nicht lesbar, zu tief oder zu viele
 * Einträge, oder eine Kopie auf M.2/erweitertem Speicher) - dann gilt die Kachel als groß. */
static void app_bytes(const char *p, int tiefe, int *n, long long *b)
{
    DIR *d = opendir(p); if (!d) { *b = -1; return; }
    struct dirent *e;
    while ((e = readdir(d)) != NULL && *n < APP_ZAEHL_MAX) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        (*n)++;
        char q[1024]; int l = snprintf(q, sizeof q, "%s/%s", p, e->d_name);
        if (l <= 0 || (size_t)l >= sizeof q) continue;
        struct stat st;
        if (lstat(q, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { if (tiefe < 8) app_bytes(q, tiefe + 1, n, b); else *b = -1; }
        else if (S_ISREG(st.st_mode) && *b >= 0) *b += (long long)st.st_size;
        if (*b < 0) break;
    }
    if (*n >= APP_ZAEHL_MAX) *b = -1;
    closedir(d);
}
static long long app_ordner_bytes(const char *id)
{
    char p[64]; struct stat st;
    snprintf(p, sizeof p, "/user/app/%s", id);
    if (lstat(p, &st) != 0 || !S_ISDIR(st.st_mode)) return -1;
    for (int x = 0; x < 8; x++) { snprintf(p, sizeof p, "/mnt/ext%d/user/app/%s", x, id); if (lstat(p, &st) == 0) return -1; }   /* Spiel auf M.2/USB-Speicher */
    snprintf(p, sizeof p, "/user/app/%s", id);
    int n = 0; long long b = 0; app_bytes(p, 1, &n, &b); return b;
}
static int app_ordner_eintraege(const char *id)
{
    char p[48]; snprintf(p, sizeof p, "/user/app/%s", id);
    DIR *d = opendir(p); if (!d) return -1;
    closedir(d);
    int n = 0; app_zaehlen(p, 1, &n); return n;
}
static int sony_einbindung_loesen(arena *a, const char *id)
{
    const char *fs = NULL, *q = NULL, *g = "";
    int m = einbindung_abfragen(a, id, &fs, &q);
    if (m == 0) return 0;
    int rg = kern_geist_regel(id, m, fs, q, eigene_spielquelle(a, id), &g);
    if (rg != GEIST_PS5UPLOAD && rg != GEIST_EIGENES_SPIEL && rg != GEIST_HINTERLASSEN) { sony_log(SP_EN ? "Tile %s: mount %s %s is neither from ps5upload nor its own game folder - left alone" : "Kachel %s: Einbindung %s %s weder von ps5upload noch der eigene Spielordner - nicht angefasst", id, fs ? fs : "?", q ? q : "?"); return -1; }
    char p[64]; snprintf(p, sizeof p, "/system_ex/app/%s", id);
    if (rg == GEIST_HINTERLASSEN) {   /* NEU 1.0.10 (14.11.2026 14:52): nie unter einem laufenden Spiel weg */
        int lf = titel_laeuft(id);
        if (lf != 0) { sony_log(SP_EN ? "Tile %s: %s - mount left alone" : "Kachel %s: %s - Einbindung nicht angefasst", id, lf > 0 ? (SP_EN ? "the game is running" : "das Spiel laeuft gerade") : (SP_EN ? "could not tell whether the game is running" : "ob das Spiel laeuft, liess sich nicht feststellen")); return -1; }
    }
    int r = unmount(p, 0);
    if (r == 0) sony_g_loesen = true;   /* Codex-Pruefung 277: jedes gelungene Aushaengen zaehlt, auch vor einem Folgeauftrag */
    int e = errno;
    const char *fs2 = NULL, *q2 = NULL;
    bool weg = einbindung_abfragen(a, id, &fs2, &q2) == 0;
    if (weg) sony_log(SP_EN ? "Tile %s: mount %s %s -> %s released before the uninstall" : "Kachel %s: Einbindung %s %s -> %s vor der Deinstallation gelöst", id, rg == GEIST_PS5UPLOAD ? (strcmp(id, "PSUP00001") ? (SP_EN ? "from the program's own tile folder" : "aus dem eigenen Kachel-Ordner des Programms") : (SP_EN ? "of ps5upload" : "von ps5upload")) : rg == GEIST_HINTERLASSEN ? (SP_EN ? "of a closed helper program" : "eines beendeten Hilfsprogramms") : (SP_EN ? "of its own game folder" : "des eigenen Spielordners"), q, p);
    else sony_log(SP_EN ? "Tile %s: mount %s -> %s could not be released (%s)" : "Kachel %s: Einbindung %s -> %s ließ sich nicht lösen (%s)", id, q, p, r ? strerror(e) : (SP_EN ? "still mounted" : "noch eingehängt"));
    return weg ? 1 : -1;
}
/* NEU 1.0.7 (da_Chris86 01.11.2026 22:03 "löschen, wenn normale Sony- oder Kachellöschungen nicht funktionieren"; PS5-Test
 * start/archiv/test_rdr2b.c 22:08, Red Dead Redemption 2 mit umgebautem Patch): kaputte Zusatzinhalt-Angaben in appinfo.db VOR Sonys
 * Deinstallation reparieren - sonst löscht Sony die Spieldaten und bricht danach ab (0x80B21B02, im PS5-Menü stürzt ShellCore ab),
 * die Kachel bleibt. Ohne Sicherung (da_Chris86 02.11.2026 15:44: auf dem USB-Stick nur das Protokoll) - geändert wird nur nach
 * Prüfung, alles oder nichts (app/spielstand_db.c).
 * 0 = nichts kaputt bzw. repariert (*z Werte), -1 = kaputt und nicht repariert (nichts geändert), -2 = nicht prüfbar */
static int zusatz_reparieren(const char *id, int *z, char *grund, size_t gl)
{
    char db[160]; snprintf(db, sizeof db, "%s/appinfo.db", plattform_db_ordner());
    return appinfo_zusatz_reparieren(db, id, z, grund, gl);
}
/* Sonys Dienst einmal je Sitzung vorbereiten: 1 = bereit, 0 = keine Antwort (10 s), sonst Fehlercode in *e */
static int sony_bereit_wert = 0;
static int sony_bereit(int *e)
{
    *e = 0;
    if (sony_bereit_wert) return 1;
    if (!sony_rufe(0, NULL, 10000, e, NULL)) return 0;
    if (*e) return -1;
    sony_bereit_wert = 1;
    return 1;
}
/* NEU 1.0.7 (Punkt 1): fürs PS4-Inventar nur nachsehen, ob Sony die Kennung im Menü führt (sceAppInstUtilAppExists, nur lesen).
 * 1 / 0 / -1 = nicht prüfbar */
static int sony_ps4_eingetragen(const char *id)
{
    int e = 0;
    if (sony_gestoert || sony_bereit(&e) != 1) return -1;
    int r = sony_eingetragen(id);
    return r == 1 || r == 0 ? r : -1;
}
/* (bis 07.11.2026 hier ps5upload_ordner_da - entfällt, siehe "mehrfach" in sony_deinstallieren) */
/* NEU 1.0.10 (da_Chris86 10.11.2026 18:15, Punkt 3): nach einem gescheiterten Sony-Auftrag ins Protokoll, ob der Eintrag noch da ist - im
 * PS5-Menü (Sony) und in Sonys Liste (app.db). Nur lesen. */
static void sony_nachher(arena *a, const char *id)
{
    int m = sony_eingetragen(id);
    const char *g = "";
    int d = db_kennung_in_appdb(a, plattform_db_ordner(), id, &g);
    sony_log(SP_EN ? "Tile %s after the attempt: in the PS5 menu %s, in Sony's list (app.db) %s%s%s" : "Kachel %s nach dem Versuch: im PS5-Menü %s, in Sonys Liste (app.db) %s%s%s", id, jn(m),
             jn(d), d < 0 && g[0] ? " - " : "", d < 0 ? g : "");
}
/* NEU 1.5 (Punkt 24b, aus #452 0x8002000D): Sonys Fehlercode in Klartext. 0x8002xxxx = Systemfehler (unten die Fehlernummer) */
static const char *sony_code_text(int e)
{
    unsigned u = (unsigned)e;
    if ((u & 0xFFFF0000u) == 0x80020000u) switch (u & 0xFFFFu) {
        case 1:  return SP_EN ? "not permitted" : "nicht erlaubt";
        case 2:  return SP_EN ? "not found" : "nicht gefunden";
        case 5:  return SP_EN ? "read/write error" : "Lese-/Schreibfehler";
        case 13: return SP_EN ? "access denied" : "Zugriff verweigert";
        case 16: return SP_EN ? "busy (in use)" : "belegt (wird gerade benutzt)";
        case 17: return SP_EN ? "already exists" : "existiert schon";
        case 22: return SP_EN ? "invalid request" : "ungültige Anfrage";
        case 30: return SP_EN ? "read-only" : "schreibgeschützt";
        default: return SP_EN ? "system error" : "Systemfehler";
    }
    if (u == 0x80AF5002u) return SP_EN ? "game data missing or still mounted" : "Spieldaten fehlen oder sind noch eingebunden";
    return SP_EN ? "unknown Sony code" : "unbekannter Sony-Code";
}
/* NEU 1.5 (Punkt 24b): lehnt Sony ab, steht im Protokoll, was beim Aufruf los war - damit die nächste Meldung die Ursache zeigt */
static void sony_ablehnung_log(arena *a, const char *id, int versuch, int e)
{
    const char *fs = NULL, *q = NULL;
    int m = einbindung_abfragen(a, id, &fs, &q);
    int lf = titel_laeuft(id), n = app_ordner_eintraege(id);
    sony_log(SP_EN ? "Tile %s: Sony refused the uninstall (request %d) - code 0x%08X: %s" : "Kachel %s: Sony lehnt die Deinstallation ab (Auftrag %d) - Code 0x%08X: %s", id, versuch, (unsigned)e, sony_code_text(e));
    sony_log(SP_EN ? "    game running: %s · ID before 0x%016llx, during the call 0x%016llx · /user/app/%s: %d entr(y/ies) · mount: %s%s%s"
                   : "    Spiel läuft: %s · Kennung vorher 0x%016llx, beim Aufruf 0x%016llx · /user/app/%s: %d Einträge · Einbindung: %s%s%s",
             jn(lf), (unsigned long long)sony_kennung_alt, (unsigned long long)sony_kennung_beim, id, n,
             m > 0 && fs ? fs : (m == 0 ? (SP_EN ? "none" : "keine") : (SP_EN ? "not checkable" : "nicht prüfbar")), m > 0 && q ? " " : "", m > 0 && q ? q : "");
}
/* da_Chris86 14.11.2026 15:51: nie "unveraendert" melden, wenn schon etwas veraendert wurde. Die Funktion merkt sich, ob sie die
 * Einbindung der Kachel geloest oder Sonys Liste repariert hat - scheitert der Auftrag danach, steht das im Grund (der Kern meldet dann TEILWEISE). */
static antwort sony_deinstallieren_innen(arena *a, const char *id, bool nur_pruefen);
static antwort sony_deinstallieren(arena *a, const char *id, bool nur_pruefen)
{
    sony_g_loesen = sony_g_rep = sony_g_dateien = false;
    antwort r = sony_deinstallieren_innen(a, id, nur_pruefen);
    if (sony_g_dateien && r.code != 200 && r.code != 226)   /* NEU 1.3: Sony hat vor der Ablehnung schon Dateien gelöscht */
        return sony_antwort_art(a, r.code == 451 ? 550 : r.code, a_fmt(a, SA("%s - bereits geändert: Sony hat dabei schon Dateien des Spiels gelöscht%s", "%s - already changed: Sony already deleted files of the game%s"), r.text ? r.text : "",
                                sony_g_loesen ? SA(", eine Einbindung wurde gelöst", ", a mount was released") : ""), r.art | ANTW_VERAENDERT);
    if ((sony_g_loesen || sony_g_rep) && r.code != 200 && r.code != 226)
        return sony_antwort_art(a, r.code == 451 ? 550 : r.code, a_fmt(a, SA("%s - bereits geändert: %s%s%s", "%s - already changed: %s%s%s"), r.text ? r.text : "",
                            sony_g_loesen ? SA("die Verknüpfung der Kachel im Systemordner wurde gelöst", "the link of the tile in the system folder was released") : "", sony_g_loesen && sony_g_rep ? SA(" und ", " and ") : "",
                            sony_g_rep ? SA("ein kaputter Eintrag in Sonys Liste wurde repariert", "a broken entry in Sony's list was repaired") : ""), r.art | ANTW_VERAENDERT);
    return r;
}
/* NEU 1.3 (da_Chris86 21.11.2026, Meldung #87 "Protokoll 87 muss lösbar sein für den User"): Reste eines Spiels, dessen Dateien an Sony
 * vorbei gelöscht wurden (z. B. mit einem Dateimanager oder per FTP) - Sony führt die Kennung nicht mehr im Menü, ihre Zeilen stehen aber noch
 * in Sonys Datenbank, die Ordner sind leer. Nur lesen. */
/* Ordner fehlt, ist leer oder (NEU 1.8, #1443) enthält nur Arbeitsdateien von Sonys Update-Einspielung - app/rest_ordner.h */
#include "rest_ordner.h"
/* 1 = an keinem Ort, an dem ein Spiel liegen kann, ist ein Spiel für die Kennung (Ordner fehlen, sind leer oder - NEU 1.8 - enthalten nur
 * Update-Arbeitsdateien); sonst *wo = der Ordner */
static int rest_kein_spiel(arena *a, const char *id, const char **wo)
{
    static const char *const ORTE[] = { "/user/app", "/mnt/ext0/user/app", "/mnt/ext1/user/app", "/system_ex/app", NULL };
    *wo = "";
    for (int i = 0; ORTE[i]; i++) {
        const char *p = a_fmt(a, "%s/%s", ORTE[i], id);
        int upd = 0;
        int r = rest_ordner_ohne_spiel(p, &upd);
        if (r != 1) { *wo = p; return r; }
        if (upd) sony_log(SP_EN ? "Tile %s: %s holds only working files of a Sony update, no game - counts as leftovers" : "Kachel %s: in %s liegen nur Arbeitsdateien einer Sony-Update-Einspielung, kein Spiel - zählt als Rest", id, p);
    }
    return 1;
}
/* NEU 1.8 (da_Chris86 10.12.2026, #1443): seit wann liegen die Reste? Zeitpunkt der letzten Änderung des ersten vorhandenen Spielordners -
 * bei einem leeren Ordner (oder nur Update-Arbeitsdateien) der Zeitpunkt, an dem sein Inhalt gelöscht wurde. "" = kein Ordner da. */
static const char *rest_datum(arena *a, const char *id)
{
    static const char *const ORTE[] = { "/user/app", "/mnt/ext0/user/app", "/mnt/ext1/user/app", "/system_ex/app", NULL };
    for (int i = 0; ORTE[i]; i++) {
        struct stat st; struct tm tm; char dz[16] = "";
        if (stat(a_fmt(a, "%s/%s", ORTE[i], id), &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        if (!localtime_r(&st.st_mtime, &tm) || tm.tm_year < 100) return "";   /* vor 2000: Uhr nicht gestellt - kein Datum nennen */
        strftime(dz, sizeof dz, SP_EN ? "%Y-%m-%d" : "%d.%m.%Y", &tm);
        return a_kopie(a, dz);
    }
    return "";
}
/* fürs Protokoll: was in den Ordnern der Kennung noch liegt (Name, Größe, Datum) - damit die Herkunft solcher Reste ablesbar ist */
static const char *rest_inhalt_ein(arena *a, const char *p, const char *vor, int tiefe, int *anz)
{
    DIR *d = opendir(p);
    if (!d) return "";
    const char *t = "";
    struct dirent *e;
    while ((e = readdir(d)) != NULL && *anz < 12) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *q = a_fmt(a, "%s/%s", p, e->d_name);
        struct stat st;
        if (lstat(q, &st) != 0) continue;
        (*anz)++;
        char dz[24] = ""; struct tm tm;
        if (localtime_r(&st.st_mtime, &tm)) strftime(dz, sizeof dz, "%Y-%m-%d %H:%M", &tm);
        if (S_ISDIR(st.st_mode)) {
            t = a_fmt(a, "%s%s%s%s/ (%s)", t, t[0] ? ", " : "", vor, e->d_name, dz);
            if (tiefe < 3) { const char *u = rest_inhalt_ein(a, q, a_fmt(a, "%s%s/", vor, e->d_name), tiefe + 1, anz); if (u[0]) t = a_fmt(a, "%s, %s", t, u); }
        } else t = a_fmt(a, "%s%s%s%s %lld B (%s)", t, t[0] ? ", " : "", vor, e->d_name, (long long)st.st_size, dz);
    }
    closedir(d);
    return t;
}
static const char *rest_inhalt(arena *a, const char *id)
{
    static const char *const ORTE[] = { "/user/app", "/user/patch", "/user/appmeta", "/system_data/priv/appmeta", NULL };
    const char *t = "";
    for (int i = 0; ORTE[i]; i++) {
        const char *p = a_fmt(a, "%s/%s", ORTE[i], id);
        struct stat st;
        if (lstat(p, &st) != 0) { t = a_fmt(a, "%s%s%s %s", t, t[0] ? "; " : "", p, SA("fehlt", "missing")); continue; }
        char dz[24] = ""; struct tm tm;
        if (localtime_r(&st.st_mtime, &tm)) strftime(dz, sizeof dz, "%Y-%m-%d %H:%M", &tm);
        int anz = 0;
        const char *u = rest_inhalt_ein(a, p, "", 1, &anz);
        t = a_fmt(a, "%s%s%s (%s): %s", t, t[0] ? "; " : "", p, dz, u[0] ? u : SA("leer", "empty"));
    }
    return t;
}
static antwort sony_deinstallieren_innen(arena *a, const char *id, bool nur_pruefen)
{
    if (!strcmp(id, SO_ID) || !strcmp(id, "PSCL00002")) return sony_antwort(a, 550, SA("550 PS5 Cleanup läuft gerade über diese App", "550 PS5 Cleanup is running through this app right now"));   /* eigener Startordner */
    if (strlen(id) != 9) return sony_antwort(a, 550, SA("550 Kennung ungültig", "550 invalid ID"));
    /* NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 4): Behandlung nach der Regel (kern_geister.c) - unklare Einbindung: 451, nichts tun */
    const char *efs = NULL, *eq = NULL, *eg = "";
    int em = einbindung_abfragen(a, id, &efs, &eq);
    int regel = kern_geist_regel(id, em, efs, eq, em == 1 ? eigene_spielquelle(a, id) : NULL, &eg);
    if (regel == GEIST_UNVERAENDERT) { if (!nur_pruefen) sony_log(SP_EN ? "Tile %s: %s - unchanged" : "Kachel %s: %s - unverändert", id, eg); return sony_antwort(a, 451, a_fmt(a, "451 %s", eg)); }
    if (nur_pruefen) return sony_antwort(a, 200, "200 OK");
    if (sony_gestoert) return sony_antwort(a, 550, SA("550 Sonys Dienst hat in dieser Sitzung schon einmal nicht geantwortet", "550 Sony's service already failed to respond once in this session"));
    {
        int e = 0, b = sony_bereit(&e);
        if (b == 0) return sony_antwort(a, 550, SA("550 Sonys Dienst antwortet nicht (Initialisierung, 10 s)", "550 Sony's service does not respond (initialization, 10 s)"));
        if (b < 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Dienst nicht verfügbar 0x%08X", "550 service not available 0x%08X"), (unsigned)e));
    }
    int vorher = sony_eingetragen(id);
    klog_printf("PS5 Cleanup: Sony-Deinstallation %s - vorher eingetragen=%d\n", id, vorher);
    if (vorher == -2) return sony_antwort(a, 550, SA("550 Sonys Dienst antwortet nicht (Statusabfrage, 5 s)", "550 Sony's service does not respond (status query, 5 s)"));
    if (vorher == 0) {
        /* NEU 1.0.7 (da_Chris86 01.11.2026, Reste ohne Kachel - z. B. L.A. Noire am 01.11. morgens): Sony führt die Kennung nicht im
         * Menü. Steht sie auch nicht in app.db (gleiche Prüfung wie der PKG Manager), gibt es keine Kachel, die stehen bleiben
         * könnte -> 226, die Dateien löscht der Kern selbst. Steht sie in app.db oder ist das unklar: nichts löschen.
         * (Bis 1.0.7: "200" - der Kern wartete 60 s auf Sony und meldete fälschlich "Sony löscht noch".) */
        const char *g = "";
        int in_db = db_kennung_in_appdb(a, plattform_db_ordner(), id, &g);
        sony_log(SP_EN ? "Tile %s: not registered with Sony, in app.db: %s%s%s" : "Kachel %s: bei Sony nicht eingetragen, in app.db: %s%s%s", id, jn(in_db), g[0] ? " - " : "", g);
        if (in_db == 0) return sony_antwort(a, 226, SA("226 nicht im PS5-Menü eingetragen und nicht in app.db - Reste ohne Kachel", "226 not listed in the PS5 menu and not in app.db - leftovers without a tile"));
        if (in_db == 1) {
            /* NEU 1.3 (da_Chris86 21.11.2026, Meldung #87): bis 1.2 hier immer "nicht sicher, nichts gelöscht" - die leeren Ordner ließen sich nie
             * entfernen. Jetzt: ist an keinem Ort mehr ein Spiel für die Kennung (Ordner leer oder weg), trägt PS5 Cleanup genau diese Kennung
             * selbst aus Sonys Datenbank aus (app/spielstand_db.c kachel_db_rest_austragen: erst prüfen, dann alles oder nichts, ohne Sicherung -
             * da_Chris86 21.11.2026 06:57), prüft nach und lässt dann den Kern die leeren Ordner löschen (226). Sony selbst wird nicht beauftragt:
             * es führt die Kennung nicht mehr (ein Auftrag für eine Kennung, die Sony nicht kennt, kam schon einmal nie zurück - SLIB00001, 29.10.2026). */
            sony_log(SP_EN ? "Tile %s: what is left - %s" : "Kachel %s: was noch da ist - %s", id, rest_inhalt(a, id));
            const char *wo = "";
            int leer = rest_kein_spiel(a, id, &wo);
            if (leer != 1) return sony_antwort(a, 550, a_fmt(a, SA("550 Sony führt die Kennung nicht im Menü, sie steht aber in app.db - in %s liegt noch etwas%s, nichts gelöscht",
                                                                   "550 Sony does not list the ID in the menu, but it is in app.db - %s still contains something%s, nothing deleted"), wo, leer < 0 ? SA(" (nicht lesbar)", " (not readable)") : ""));
            const char *seit = rest_datum(a, id);   /* NEU 1.8: vor dem Löschen merken - danach ist der Ordner weg */
            char g2[1200] = ""; int z = 0;
            int pr = kachel_db_rest_austragen(plattform_db_ordner(), id, 1, &z, g2, sizeof g2);
            sony_log(SP_EN ? "Tile %s in Sony's database: %s" : "Kachel %s in Sonys Datenbank: %s", id, g2);
            if (pr != 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Sony führt die Kennung nicht im Menü, sie steht aber in app.db - austragen geht nicht (%s), nichts gelöscht",
                                                                 "550 Sony does not list the ID in the menu, but it is in app.db - cannot be removed (%s), nothing deleted"), g2));
            int r = kachel_db_rest_austragen(plattform_db_ordner(), id, 0, &z, g2, sizeof g2);
            sony_log(SP_EN ? "Tile %s from Sony's database: %s" : "Kachel %s aus Sonys Datenbank: %s", id, g2);
            if (r != 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Sony führt die Kennung nicht im Menü, sie steht aber in app.db - austragen fehlgeschlagen (%s), nichts gelöscht",
                                                                "550 Sony does not list the ID in the menu, but it is in app.db - removing failed (%s), nothing deleted"), g2));
            const char *g3 = "";
            int nach = db_kennung_in_appdb(a, plattform_db_ordner(), id, &g3);
            sony_log(SP_EN ? "Tile %s afterwards in app.db: %s%s%s" : "Kachel %s danach in app.db: %s%s%s", id, jn(nach), g3[0] ? " - " : "", g3);
            if (nach != 0) return sony_antwort_art(a, 550, a_fmt(a, SA("550 aus Sonys Datenbank ausgetragen, die Nachprüfung findet die Kennung aber noch (%s) - Ordner nicht gelöscht",
                                                                        "550 removed from Sony's database, but the check still finds the ID (%s) - folders not deleted"), nach == 1 ? SA("steht noch in app.db", "still in app.db") : g3), ANTW_VERAENDERT);
            return sony_antwort_art(a, 226, seit[0]   /* NEU 1.8: mit Datum - der Kern zeigt diesen Text dann beim Eintrag */
                ? a_fmt(a, SA("226 Rest eines Spiels, dessen Dateien am %s an Sony vorbei gelöscht wurden – aus Sonys Datenbank ausgetragen",
                              "226 leftover of a game whose files were deleted outside Sony on %s – removed from Sony's database"), seit)
                : SA("226 Rest eines an Sony vorbei gelöschten Spiels - aus Sonys Datenbank ausgetragen, die Reste löscht PS5 Cleanup",
                     "226 leftover of a game deleted outside Sony - removed from Sony's database, PS5 Cleanup deletes the leftovers"), ANTW_DB_AUSGETRAGEN);   /* art: Codex-Prüfung 459 */
        }
        return sony_antwort(a, 550, a_fmt(a, SA("550 nicht im PS5-Menü eingetragen, app.db ließ sich nicht prüfen (%s) - nichts gelöscht", "550 not listed in the PS5 menu, app.db could not be checked (%s) - nothing deleted"), g));
    }
    if (vorher < 0) return sony_antwort(a, 550, SA("550 ob die Kachel eingetragen ist, ließ sich vorher nicht prüfen - Sony nicht beauftragt", "550 whether the tile is listed could not be checked beforehand - Sony was not asked"));   /* 01.11.2026 (Prüfung) */
    /* NEU 1.2 (Bestandsaufnahme 14.11.2026 Punkt 10): das Programm der Kachel wird nicht mehr hier eigens gesucht und beendet - vor dem
     * Löschen schließt PS5 Cleanup ohnehin alle nachgeladenen Programme (plattform_fremde_schliessen). Bis 1.1 stand hier
     * kachel_programm_beenden: fand auf FW 12.00 nie etwas ("Anschlüsse nicht abfragbar") und beendete dann namenlose Programme auf Verdacht. */
    /* Codex-Pruefung 271 (1): vor jeder Aenderung pruefen, ob das Spiel laeuft - sonst waere die Zusatzinhalt-Reparatur schon geschrieben */
    /* NEU 1.8 (#1736): hängengebliebene Einbindungen im Spielbereich eines nicht laufenden Spiels zuerst lösen (titel_laeuft_rest) - für jede Regel */
    int lf_rest = titel_laeuft_rest(id);
    if (regel == GEIST_HINTERLASSEN && lf_rest == 2) return sony_antwort(a, 451, rest_geloest > 0   /* Prüfung 670 (3): Teil-Lösen nennen */
        ? a_fmt(a, SA("451 das Spiel läuft nicht, aber in seinem Spielbereich hängt eine Einbindung fest - Kachel unverändert, %d hängengebliebene Einbindung(en) wurden gelöst (PS5 neu starten, dann noch einmal löschen)", "451 the game is not running, but a mount is stuck in its game area - tile unchanged, %d leftover mount(s) were released (restart the PS5, then delete again)"), rest_geloest)
        : SA("451 das Spiel läuft nicht, aber in seinem Spielbereich hängt eine Einbindung fest - unverändert (PS5 neu starten, dann noch einmal löschen)", "451 the game is not running, but a mount is stuck in its game area - unchanged (restart the PS5, then delete again)"));
    if (regel == GEIST_HINTERLASSEN && lf_rest != 0) return sony_antwort(a, 451, SA("451 das Spiel läuft gerade oder das ließ sich nicht feststellen - unverändert (Spiel schließen, dann noch einmal löschen)", "451 the game is running or that could not be determined - unchanged (close the game, then delete again)"));
    /* da_Chris86 14.11.2026 15:29 (Codex-Pruefung 273): erst alles pruefen und die Einbindung loesen, dann erst Sonys Liste anfassen -
     * wird die Loeschung verweigert, ist vorher nichts in appinfo.db geaendert. Die spaeteren Aufrufe unten finden dann keine Einbindung mehr. */
    bool geloest = false;   /* Codex-Pruefung 275: danach kein weiteres Loesen vor dem ersten Sony-Auftrag - nach der Reparatur gibt es keine Ablehnung mit unveraendert mehr */
    if (regel == GEIST_PS5UPLOAD || regel == GEIST_EIGENES_SPIEL || regel == GEIST_HINTERLASSEN) {
        if (sony_einbindung_loesen(a, id) < 0) return sony_antwort(a, 451, SA("451 die Einbindung der Kachel ließ sich nicht lösen (läuft das Spiel noch: schließen, dann noch einmal löschen)", "451 the mount of the tile could not be released (if the game is still running: close it, then delete again)"));
        geloest = true;
    }
    /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 13:48): PS4-Spiele von ps4mount - ps4mount bindet seine Ordner /system_data/ps4mount/... über
     * /user/app/<ID>, /user/patch/<ID> und /user/addcont/<ID>... ein. Der PS4Mount im Cooling Center hängt beim Beenden NICHT aus ("[main] worker
     * stopped"); Sony löschte dann durch die Einbindung hindurch ps4mounts Verweise und lehnte ab (0x80AF5002) - die Kachel blieb ohne Spiel.
     * ps4mount selbst macht es so (gasb07/ps4mount src/main.c app_remove): erst aushängen (nicht erzwungen), dann Sony beauftragen. Genau das,
     * nur für Einbindungen aus /system_data/ps4mount/ und nie unter einem laufenden Spiel. Geht es nicht: unverändert, Sony wird nicht beauftragt. */
    if (!strncmp(id, "CUSA", 4)) {
        int pr = p4m_einbindungen_loesen(id);
        if (pr == -2) {   /* die Antwort sagt selbst, was verändert ist (sony_g_loesen bleibt aus - sonst hängt die Hülle einen zweiten Satz an) */
            return sony_antwort_art(a, 553, SA("553 bereits geändert: ps4mount hatte das Spiel eingebunden - ein Teil der Einbindungen ist gelöst, ein Teil ließ sich nicht lösen (läuft das Spiel noch: schließen, dann noch einmal löschen)",
                                               "553 already changed: ps4mount had the game mounted - some mounts were released, some could not be released (if the game is still running: close it, then delete again)"), ANTW_VERAENDERT); }
        if (pr < 0) return sony_antwort(a, 451, SA("451 ps4mount hat das Spiel noch eingebunden und die Einbindung ließ sich nicht lösen (läuft das Spiel noch: schließen, dann noch einmal löschen) - unverändert",
                                                     "451 ps4mount still has the game mounted and the mount could not be released (if the game is still running: close it, then delete again) - unchanged"));
        if (pr > 0) { geloest = true; sony_g_loesen = true; }
    }
    {   /* NEU 1.0.7 (da_Chris86 01.11.2026 22:03, Test B 22:08): kaputte Zusatzinhalt-Angaben zuerst reparieren */
        char zg[320] = ""; int zz = 0;
        int zr = zusatz_reparieren(id, &zz, zg, sizeof zg);
        if (zr == -1) return sony_antwort(a, 550, a_fmt(a, SA("550 kaputte Zusatzinhalt-Angaben ließen sich nicht reparieren (%s) - nichts gelöscht%s", "550 broken add-on entries could not be repaired (%s) - nothing deleted%s"), zg, geloest ? SA(" (die Einbindung der Kachel ist schon gelöst)", " (the mount of the tile is already released)") : ""));
        if (zr == -2) sony_log(SP_EN ? "Tile %s: add-on entries could not be checked (%s) - Sony is asked as before" : "Kachel %s: Zusatzinhalt-Angaben nicht prüfbar (%s) - Sony wird wie bisher beauftragt", id, zg);
        if (zr == 0 && zz > 0) sony_g_rep = true;
        if (zr == 0 && zz > 0) sony_log(SP_EN ? "Tile %s: %d broken add-on entr(y/ies) in appinfo.db set to 0" : "Kachel %s: %d kaputte Zusatzinhalt-Angabe(n) in appinfo.db auf 0 gesetzt", id, zz);
    }
    bool ps5upload = regel == GEIST_PS5UPLOAD;
    /* NEU 1.0.7 (da_Chris86 01.11.2026 23:19): Ordner-Spiel - Einbindung des eigenen Spielordners lösen, dann EIN Sony-Auftrag wie sonst */
    int e = 0, jetzt = 1;
    /* NEU 1.0.7 (Punkt 3, nur ps5upload): Sony nimmt an, der Eintrag bleibt aber - auf neuerer Firmware legt die Registrierung über
     * AppInstallAll zwei Einträge an, eine Deinstallation entfernt einen (ps5upload webui_tile.c:180, gemessen auf FW 13.x). Darum
     * höchstens zwei weitere kontrollierte Versuche (je bis 20 s warten, nach dem letzten bis 60 s). Alle anderen Kacheln: EIN Auftrag,
     * bis 60 s warten - wie 1.0.6 und wie im echten Test auf FW 12.00 (31.10.2026). Nur Sonys Dienst, kein SQLite. */
    /* NEU 1.0.7 (01.11.2026, nach der unabhängigen Prüfung): mehrere Aufträge nur für nachweislich unterstützte Anwendungen (da_Chris86
     * 31.10.2026 21:50, Punkt 4), also nur PS5Upload - mit Einbindung (PS5-Test 01.11.2026, FW 12.00, PS5Upload 10: 2 Aufträge nötig)
     * und auch ohne Einbindung (PS5Upload läuft gerade nicht, z. B. nach einem Neustart), wenn sein eigener Kachel-Ordner da ist.
     * Alle anderen Kacheln: EIN Auftrag (PS5-Test 8/9 am 30.10.2026: 21 Kacheln, je ein Auftrag genügte). */
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:40): auch ohne den eigenen Kachel-Ordner von ps5upload - der war auf da_Chris86s PS5 schon gelöscht,
     * PS5 Cleanup beauftragte Sony darum nur einmal, die Kachel blieb eingetragen (FW 12.00 braucht zwei Aufträge, Test 01.11.2026) und Sony
     * entfernte die Dateien danach im Hintergrund - übrig blieb eine Kachel ohne App. Jede andere Einbindung bleibt wie bisher unangetastet
     * (em == 0: keine Einbindung). */
    bool mehrfach = ps5upload || (em == 0 && !strcmp(id, "PSUP00001"));
    /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026, "Alles bereinigen" auf FW 12.00: FPS-Monitor-Panel FPSM00001 blieb nach Sonys Zusage
     * 5 Minuten eingetragen, der 2. Auftrag entfernte sie sofort - wie PS5Upload: zwei Einträge, ein Auftrag entfernt einen). Für jede
     * KLEINE Kachel (App-Ordner höchstens 512 MB, z. B. Homebrew mit mount.lnk) wie bei PS5Upload nach 20 s der nächste Auftrag - Sony
     * braucht für so wenig Daten nur Sekunden. Große Spiele behalten die volle Wartezeit (Sony löscht dort lange im Hintergrund, ein
     * 2. Auftrag mitten hinein würde abgelehnt). Gemessen VOR dem 1. Auftrag. Keine Liste von Programmen. */
    bool klein = false;
    if (!mehrfach) { long long ab = app_ordner_bytes(id); if (ab >= 0 && ab <= 512LL * 1024 * 1024) mehrfach = klein = true; }
    /* NEU 1.0.10 (Forum 10.11.2026, TabShifter: "zwei Versionen mit unterschiedlichen Einträgen" in app.db, die Kachel ließ sich weder
     * starten noch löschen): doppelte Einträge gibt es nicht nur bei PS5Upload. Jetzt für JEDE Kachel: bleibt sie nach Sonys Zusage
     * eingetragen, bis zu zwei weitere Aufträge. PS5Upload wartet wie bisher je 20 s, alle anderen je bis 60 s (wie bisher beim
     * einzigen Auftrag) - eine Kachel, die schon beim ersten Mal geht, merkt davon nichts. */
    int versuche = 3, gemacht = 0;
    bool einbindung_abbruch = false;
    int dateien_vorher = app_ordner_eintraege(id);   /* NEU 1.3 */
    for (int versuch = 1; versuch <= versuche; versuch++) {
        if (versuch > 1) {
            sony_log(SP_EN ? "Tile %s: Sony accepted, but the entry is still there - attempt %d of 3" : "Kachel %s: Sony hat angenommen, der Eintrag ist aber noch da - Versuch %d von 3", id, versuch);
            if (sony_einbindung_loesen(a, id) < 0) { einbindung_abbruch = true; break; }
        }
        /* NEU 1.1 (Codex-Prüfung 295, P2): hatte Sony den 1. Auftrag schon angenommen, muss das im Grund stehen - sonst meldet der Kern
         * "die App bleibt vollständig erhalten", obwohl Sony sie noch im Hintergrund entfernen kann (kachel_bleibt erkennt "angenommen") */
        if (!sony_rufe(2, id, 30000, &e, NULL))
            return sony_antwort_art(a, 550, versuch > 1 ? a_fmt(a, SA("550 Sony hat den 1. Auftrag angenommen, der %d. antwortet nicht (30 s) - die Kachel ist noch eingetragen", "550 Sony accepted the 1st request, request %d does not respond (30 s) - the tile is still listed"), versuch)
                                                    : SA("550 Sony antwortet nicht (Deinstallation, 30 s) - der Auftrag ist vielleicht schon angenommen, Sony kann die App noch entfernen", "550 Sony does not respond (uninstall, 30 s) - the request may already be accepted, Sony may still remove the app"), ANTW_ANGENOMMEN);   /* Codex-Prüfung 296 (1) */
        gemacht = versuch;
        klog_printf("PS5 Cleanup: Sony-Deinstallation %s -> 0x%08X (Versuch %d)\n", id, (unsigned)e, versuch);
        if (e) { sony_nachher(a, id); int dn = app_ordner_eintraege(id); if (dateien_vorher > 0 && dn >= 0 && dn < dateien_vorher) sony_g_dateien = true; }   /* NEU 1.0.10; 1.3: Dateien schon weg? */
        if (e) sony_ablehnung_log(a, id, versuch, e);   /* NEU 1.5 (Punkt 24b) */
        /* NEU 1.5 (Punkt 24b, #452): lehnt Sony den ERSTEN Auftrag ab, nach 5 s genau ein zweiter Versuch - Ergebnis ins Protokoll.
         * Nimmt Sony ihn an, geht es weiter wie sonst; lehnt Sony wieder ab, bleibt es bei 553 wie bisher. */
        if (e && versuch == 1) {
            sony_warte(5000);
            int e2 = 0;
            if (!sony_rufe(2, id, 30000, &e2, NULL))
                return sony_antwort_art(a, 550, SA("550 Sony hat zuerst abgelehnt, der 2. Versuch antwortet nicht (30 s) - der Auftrag ist vielleicht angenommen, Sony kann die App noch entfernen", "550 Sony refused first, the 2nd try does not respond (30 s) - the request may be accepted, Sony may still remove the app"), ANTW_ANGENOMMEN);
            klog_printf("PS5 Cleanup: Sony-Deinstallation %s -> 0x%08X (2. Versuch nach Ablehnung)\n", id, (unsigned)e2);
            if (e2) sony_log(SP_EN ? "    2nd try after 5 s: refused again (0x%08X: %s)" : "    2. Versuch nach 5 s: wieder abgelehnt (0x%08X: %s)", (unsigned)e2, sony_code_text(e2));
            else sony_log(SP_EN ? "    2nd try after 5 s: accepted" : "    2. Versuch nach 5 s: angenommen");
            e = e2;
        }
        /* Codex-Prüfung 574 (P2): lehnt Sony den nächsten Auftrag einer kleinen Kachel ab, arbeitet es vielleicht noch am ersten - dann die
         * volle Wartezeit des ersten Auftrags abwarten (wie vor 1.4), bevor es als Fehler gilt */
        if (e && versuch > 1 && klein) {
            sony_log(SP_EN ? "Tile %s: Sony refused request %d (0x%08X) - waiting for the 1st request (up to 5 minutes)" : "Kachel %s: Sony hat den %d. Auftrag abgelehnt (0x%08X) - warte auf den 1. Auftrag (bis 5 Minuten)", id, versuch, (unsigned)e);
            int rest = 300 - 20 * (versuch - 1);
            plattform_sony_versuch = versuch; plattform_sony_warte_ende = (long)time(NULL) + rest;
            for (int i = 0; i < rest && (jetzt = sony_eingetragen(id)) == 1; i++) sony_warte(1000);
            plattform_sony_warte_ende = 0;
            if (jetzt != 1) break;
        }
        if (e && versuch > 1) return sony_antwort_art(a, 550, a_fmt(a, SA("550 Sony hat den 1. Auftrag angenommen, den %d. abgelehnt (0x%08X) - die Kachel ist noch eingetragen", "550 Sony accepted the 1st request, refused request %d (0x%08X) - the tile is still listed"), versuch, (unsigned)e), ANTW_ANGENOMMEN);
        /* NEU 1.0.10 (Codex-Prüfung 171, 1): 553 = Sony hat den ERSTEN Auftrag ausdrücklich abgelehnt, nichts wurde angenommen - nur dann
         * darf der Kern eine gewählte Homebrew-Kachel gezielt aus Sonys Datenbank austragen (kein Wettlauf mit einem laufenden Auftrag) */
        if (e) return sony_antwort(a, 553, a_fmt(a, SA("553 Sony hat abgelehnt (0x%08X)", "553 Sony refused (0x%08X)"), (unsigned)e));
        int warten = (mehrfach && versuch < versuche) ? 20 : 300;   /* NEU 1.1 (15.11.2026, wie ps5upload: bis 5 Minuten; bis 1.0.10 60 s) */
        plattform_sony_versuch = versuch; plattform_sony_warte_ende = (long)time(NULL) + warten;   /* NEU 1.4: nur Anzeige */
        for (int i = 0; i < warten && (jetzt = sony_eingetragen(id)) == 1; i++) sony_warte(1000);
        plattform_sony_warte_ende = 0;
        if (jetzt != 1) break;
    }
    klog_printf("PS5 Cleanup: Sony-Deinstallation %s - danach eingetragen=%d\n", id, jetzt);
    if (jetzt == 1) sony_log(SP_EN ? "Tile %s: still registered after %d request(s) - stays in the menu" : "Kachel %s: nach %d Auftrag/Aufträgen noch eingetragen - bleibt im Menü", id, gemacht);
    if (jetzt == 1) sony_nachher(a, id);   /* NEU 1.0.10 */
    if (jetzt == 1 && einbindung_abbruch) return sony_antwort_art(a, 550, a_fmt(a, SA("550 Sony hat angenommen, die Kachel ist aber noch eingetragen - vor dem %d. Auftrag ließ sich die Einbindung nicht lösen, abgebrochen", "550 Sony accepted, but the tile is still listed - before request %d the mount could not be released, stopped"), gemacht + 1), ANTW_ANGENOMMEN);
    if (jetzt == 1) return sony_antwort_art(a, 550, gemacht > 1 ? a_fmt(a, SA("550 Sony hat angenommen, die Kachel ist nach %d Aufträgen aber noch eingetragen", "550 Sony accepted, but the tile is still listed after %d requests"), gemacht) : SA("550 Sony hat angenommen, die Kachel ist nach 5 Minuten aber noch eingetragen", "550 Sony accepted, but the tile is still listed after 5 minutes"), ANTW_ANGENOMMEN);
    if (jetzt == -2) return sony_antwort_art(a, 550, SA("550 Sony hat angenommen, die Statusabfrage antwortet aber nicht", "550 Sony accepted, but there is no answer to the status query"), ANTW_ANGENOMMEN);
    if (jetzt < 0) return sony_antwort_art(a, 550, SA("550 Sony hat angenommen, ob die Kachel ausgetragen ist, ließ sich nicht prüfen", "550 Sony accepted, but whether the tile was removed could not be checked"), ANTW_ANGENOMMEN);
    return sony_antwort(a, 200, "200 OK");
}
/* NEU 1.0.6: eigener Startordner bei der Selbstentfernung (start/startordner.h - nur die eigenen Dateien) */
static int startordner_weg(arena *a, bool nur_pruefen, const char **text)
{
    static char t[300];
    *text = NULL;
    SW_EN = SP_EN ? 1 : 0;   /* NEU 1.1 (Codex-Prüfung 326): Texte aus startordner.h in der Sprache der Oberfläche */
    if (nur_pruefen) { int z = so_zustand(); if (z < 0) { *text = a_kopie(a, SP_EN ? SO_DIR " does not clearly belong to PS5 Cleanup - stays." : SO_DIR " gehört nicht eindeutig zu PS5 Cleanup - bleibt."); return -1; } return z; }
    int r = so_entfernen(t, sizeof t);
    klog_printf("PS5 Cleanup: Startordner entfernen -> %d %s\n", r, t);
    if (t[0]) *text = a_kopie(a, t);
    return r;
}
/* NEU 1.0.7: /system_ex für leere Einhängeordner von ShadowMount öffnen (start/startordner.h so_oeffnen) */
static int system_ex_oeffnen(arena *a, const char **text)
{
    static char t[300];
    *text = NULL;
    SW_EN = SP_EN ? 1 : 0;   /* NEU 1.1 (Codex-Prüfung 326) */
    int vor = so_ist_ro(); so_nm_r = -99; so_nm_e = 0;
    int r = so_oeffnen(t, sizeof t);
    klog_printf("PS5 Cleanup: /system_ex öffnen -> %d %s\n", r, t);
    if (r == 1 && vor == 1 && plattform_meldung)   /* da_Chris86 14.11.2026 18:38: sichtbar machen, dass es offen bleibt */
        plattform_meldung(SP_EN ? "/system_ex is now writable and stays so until the next restart of the PS5 (like with ShadowMount)."
                                : "/system_ex ist jetzt beschreibbar und bleibt es bis zum nächsten Neustart der PS5 (wie bei ShadowMount).");
    if (r != 1 && plattform_meldung) {   /* da_Chris86 14.11.2026 16:36: Zustand, Rückgabewert und Fehler ins Protokoll */
        char m[420];
        if (so_nm_r == -99) snprintf(m, sizeof m, "/system_ex beschreibbar machen: Ergebnis %d, kein Umhänge-Versuch, schreibgeschützt vorher=%d jetzt=%d (1 ja, 0 nein, -1 unbekannt)", r, vor, so_ist_ro());
        else snprintf(m, sizeof m, "/system_ex beschreibbar machen: Ergebnis %d, nmount-Rückgabe %d, Fehler %d (%s), schreibgeschützt vorher=%d jetzt=%d (1 ja, 0 nein, -1 unbekannt)", r, so_nm_r, so_nm_e, so_nm_e ? strerror(so_nm_e) : "keiner", vor, so_ist_ro());
        plattform_meldung(m);
    }
    if (t[0]) *text = a_kopie(a, t);
    return r;
}
static volatile int selbst_uebergeben_ok = 0;   /* NEU 1.0.7: dann stellt der Hintergrundteil /system_ex zurück */
static int hintergrund_fragen(const char *pfad, const char *erwartet, char *t, size_t tl);   /* weiter unten (seit 1.0.8 in allen Fassungen) */
static int selbst_uebergeben(arena *a, bool kachel, bool startordner, const char **text)
{
    char t[300], pfad[320];
    snprintf(pfad, sizeof pfad, "/ps5cleanup-selbstweg?kachel=%d&start=%d&en=%d%s%s", kachel ? 1 : 0, startordner ? 1 : 0, SP_EN ? 1 : 0,
             prot_stick[0] ? "&prot=" : "", prot_stick);   /* NEU 1.0.7: Protokoll auf dem Stick (nur Buchstaben, Ziffern, / _ - .); NEU 1.1: Sprache */
    int r = hintergrund_fragen(pfad, "PS5CLEANUP-UEBERNOMMEN", t, sizeof t);
    klog_printf("PS5 Cleanup: Übergabe der Selbstentfernung an den Hintergrundteil (%s) -> %d %s\n", pfad, r, t);
    if (r == 1 && startordner) selbst_uebergeben_ok = 1;
    *text = a_kopie(a, t);
    return r;
}
bool plattform_neustart_uebergeben(void)
{
    char t[300];
    int r = hintergrund_fragen("/ps5cleanup-neustart", "PS5CLEANUP-NEUSTART-OK", t, sizeof t);
    klog_printf("PS5 Cleanup: Neustart an den Hintergrundteil -> %d %s\n", r, t);
    return r == 1;
}
/* Neustart über den Systemdienst (PS5-Suite 7.3: sceSystemServiceRequestReboot - nicht der rohe reboot()-Aufruf,
 * der die Konsole hängen lassen kann). da_Chris86 28.10.2026 23:19: nur Neustart und Beenden, kein Ruhemodus/Ausschalten. */
int sceSystemServiceRequestReboot(void);
/* NEU 1.9: die App öffnen wie ein Kachel-Druck - wie start/start_hbldr.c start_normal(nach_vorn) bzw. _werkzeuge/ps5_app_start
 * (sceLncUtilLaunchApp; holt eine laufende App auch zurück: 0x8094000C = "läuft schon"). Verändert nichts an Dateien. */
int plattform_app_codes[2] = { 1, 1 };
typedef struct { uint32_t sz; int32_t user_id; uint32_t app_opt; uint64_t crash_report; uint32_t check_flag; } md_lnc_ctx_t;
int sceLncUtilInitialize(void); int sceLncUtilLaunchApp(const char *tid, const char **argv, md_lnc_ctx_t *c);
int sceUserServiceInitialize(void *p); int sceUserServiceGetForegroundUser(int32_t *u);
#include <sys/user.h>
/* Prüfung 757 B3: Sekunden seit dem Start von kstuff, -1 = läuft nicht oder nicht feststellbar (wie start/app_kachel.c app_kstuff_alter) */
static int kstuff_alter(void)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 }; size_t n = 0; long start = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || n == 0) return -1;
    n += n / 4 + 4096;
    unsigned char *b = malloc(n); if (!b) return -1;
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { free(b); return -1; }
    for (size_t q = 0; q + sizeof(struct kinfo_proc) <= n && !start; ) {
        struct kinfo_proc *ki = (struct kinfo_proc *)(b + q);
        if (ki->ki_structsize <= 0 || q + (size_t)ki->ki_structsize > n) break;
        q += (size_t)ki->ki_structsize;
        if (!strncasecmp(ki->ki_comm, "kstuff", 6)) start = (long)ki->ki_start.tv_sec;
    }
    free(b);
    struct timeval jetzt; if (start <= 0 || gettimeofday(&jetzt, NULL) != 0) return -1;
    long a = (long)jetzt.tv_sec - start;
    return a >= 0 && a < 100000 ? (int)a : -1;   /* unplausible Uhr: nicht warten */
}
int plattform_app_oeffnen(void)
{
    /* Prüfung 695 (P2-1): der Hintergrund ist ein eigener Prozess - den Benutzerdienst selbst starten (wie start/ps5cleanup.c und
     * _werkzeuge/ps5_app_start); "läuft schon" (0x80960003) ist kein Fehler */
    static int us_an = 0, lnc_an = 0;
    plattform_app_codes[0] = plattform_app_codes[1] = 1;   /* Prüfung 750 P3-3: je Aufruf neu - nie Codes eines früheren Laufs */
    if (!us_an) { int r = sceUserServiceInitialize(NULL); klog_printf("PS5 Cleanup: App öffnen - Benutzerdienst -> 0x%08X\n", (unsigned)r); us_an = 1; }
    int32_t u = -1;
    int ru = sceUserServiceGetForegroundUser(&u);
    if (ru != 0 || u < 0) { klog_printf("PS5 Cleanup: App öffnen - kein angemeldeter Benutzer (0x%08X)\n", (unsigned)ru); return ru ? ru : -1; }
    if (!lnc_an) { sceLncUtilInitialize(); lnc_an = 1; }
    md_lnc_ctx_t c = { sizeof c, u, 0, 0, 0 };
    /* Prüfung 695 (P3-3): zuerst die App (Kachel PSCL00001), ohne sie die Oberfläche der ELF (Startordner PSCL00002) */
    static const char *const ID[] = { "PSCL00001", "PSCL00002" };
    /* NEU 2.0 (27.12.2026): ab FW 14.00 öffnet PSCL00002 nur mit kstuff (signiertes App-Programm im Startordner, geprüft auf der .43 mit 14.23).
     * Abgestürzt war dort nur der alte Weg über den Debugger (Prüfung 746 P2-1). Ohne kstuff wie bisher kein Versuch */
    SwVersion v; memset(&v, 0, sizeof v); v.size = sizeof v;
    const int ab14 = sceKernelGetProsperoSystemSwVersion(&v) == 0 && v.version && ((v.version >> 24) & 0xFF) >= 0x14;
    int e = -1;
    for (int ka; (ka = kstuff_alter()) >= 0 && ka < (ab14 ? KSTUFF_RUHE_14_S : KSTUFF_RUHE_S); ) {   /* Prüfung 757 B3 (F-021): nie eine App öffnen, solange kstuff sich einrichtet */
        klog_printf("PS5 Cleanup: kstuff läuft erst %d s - App erst danach öffnen\n", ka); sleep((unsigned)((ab14 ? KSTUFF_RUHE_14_S : KSTUFF_RUHE_S) - ka));
    }
    for (int i = 0; i < (ab14 && kstuff_alter() < 0 ? 1 : 2); i++) {
        e = sceLncUtilLaunchApp(ID[i], NULL, &c);
        plattform_app_codes[i] = e;
        klog_printf("PS5 Cleanup: App für Sonys Löschdienst öffnen (sceLncUtilLaunchApp %s) -> 0x%08X\n", ID[i], (unsigned)e);
        if (e >= 0 || e == (int)0x8094000C) return e >= 0 ? e : 0;   /* 0x8094000C: läuft schon - Sony holt sie dabei nach vorne */
    }
    return e;
}
bool plattform_neustart(void) { int e = sceSystemServiceRequestReboot(); klog_printf("PS5 Cleanup: Neustart -> 0x%08X\n", (unsigned)e); return e == 0; }
/* NEU 1.0.7: Hinweis nach ○ an die Abschlussmeldung des Hintergrundteils hängen */
bool plattform_hinweis_uebergeben(int art, bool englisch)
{
    char t[300], pfad[80];
    snprintf(pfad, sizeof pfad, "/ps5cleanup-hinweis?art=%d&en=%d", art == 2 ? 2 : 1, englisch ? 1 : 0);
    int r = hintergrund_fragen(pfad, "PS5CLEANUP-HINWEIS-OK", t, sizeof t);
    klog_printf("PS5 Cleanup: Hinweis an den Hintergrundteil (%s) -> %d %s\n", pfad, r, t);
    return r == 1;
}
#else
/* Simulation/Testfassungen: Sonys Dienst ist nie eingebunden - die Simulation prüft nur und führt "auf dem Papier" aus */
static antwort sony_deinstallieren(arena *a, const char *id, bool nur_pruefen)
{
    if (!strcmp(id, SO_ID)) return sony_antwort(a, 550, SA("550 PS5 Cleanup läuft gerade über diese App", "550 PS5 Cleanup is running through this app right now"));
    return nur_pruefen ? sony_antwort(a, 200, "200 OK") : sony_antwort(a, 550, SA("550 nicht eingebaut", "550 not built in"));
}
/* Simulation: nur nachsehen, ob der eigene Startordner da ist ("würde gelöscht") */
static int startordner_weg(arena *a, bool nur_pruefen, const char **text)
{
    (void)nur_pruefen; *text = NULL;
    int z = so_zustand();
    if (z < 0) { *text = a_kopie(a, SA(SO_DIR " gehört nicht eindeutig zu PS5 Cleanup - bleibt.", SO_DIR " does not clearly belong to PS5 Cleanup - stays.")); return -1; }
    return z;
}
bool plattform_neustart(void) { return false; }
bool plattform_neustart_uebergeben(void) { return false; }   /* Simulation: es wird nichts übergeben */
bool plattform_hinweis_uebergeben(int art, bool englisch) { (void)art; (void)englisch; return false; }   /* Simulation: nichts übergeben */
int plattform_app_codes[2] = { 1, 1 };
int plattform_app_oeffnen(void) { return -1; }   /* NEU 1.9: Test-/Simulationsfassungen löschen keine Aufnahmen - nichts öffnen */
#endif
/* NEU 2.0 (27.12.2026): läuft unsere App? (plattform.h) Jede Sekunde gefragt, darum nur Programme, die so heißen: jede App heißt "eboot.bin", die
 * Oberfläche der ELF nennt sich "ps5cleanup_ui". Welche App es ist, sagt sceKernelGetAppInfo (Titel-Nummer nach dem Muster AAAA00000 gesucht,
 * wie proz_titel) */
#include <sys/user.h>
int sceKernelGetAppInfo(int pid, void *info);
int plattform_app_prozess(void)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || n == 0) return -1;
    n += n / 4 + 4096;
    unsigned char *b = malloc(n);
    if (!b) return -1;
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { free(b); return -1; }
    int erg = 0;
    for (size_t q = 0; q + sizeof(struct kinfo_proc) <= n; ) {
        struct kinfo_proc *ki = (struct kinfo_proc *)(b + q);
        if (ki->ki_structsize <= 0 || q + (size_t)ki->ki_structsize > n) { erg = -1; break; }
        q += (size_t)ki->ki_structsize;
        char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
        if (!strstr(nm, "eboot") && strcmp(nm, "ps5cleanup_ui")) continue;
        unsigned char info[256]; memset(info, 0, sizeof info); int titel = 0, unser = 0;
        if (sceKernelGetAppInfo((int)ki->ki_pid, info) == 0)
            for (size_t i = 0; i + 9 <= sizeof info && !titel; i++) {
                int ok = 1; for (int k = 0; k < 9 && ok; k++) ok = k < 4 ? info[i + k] >= 'A' && info[i + k] <= 'Z' : info[i + k] >= '0' && info[i + k] <= '9';
                if (ok) { titel = 1; unser = !memcmp(info + i, "PSCL00001", 9) || !memcmp(info + i, "PSCL00002", 9); }
            }
        if (unser) { erg = (int)ki->ki_pid; break; }
        if (!titel) erg = -1;   /* unklar - außer unsere App findet sich noch */
    }
    free(b);
    return erg;
}

/* =====================================================================================================================
 * NEU 1.0.7 (da_Chris86 01.11.2026 17:31 "Neuaufbau der Datenbank ist inakzeptabel", 18:11 "alles in einem sauberen Rutsch",
 * 18:27 "wir machen alles"): Bilder/Videos und Spielstände ohne leere Einträge entfernen - Befehle siehe kern/zugriff.h.
 * In allen Fassungen werden nur die Prüfungen gemacht; gelöscht/ausgetragen wird nur in der echten Fassung (KERN_LOESCHEN).
 * ===================================================================================================================== */
#include <dlfcn.h>
#include <dirent.h>
#ifdef KERN_LOESCHEN
#include "spielstand_db.h"
#endif
static __attribute__((unused)) bool da_lstat(const char *p) { struct stat st; return lstat(p, &st) == 0; }
/* NEU 1.4 (Codex-Prüfung 586): eine normale Datei unter /user/av_contents/, kein Teil des Wegs ist eine Verknüpfung */
static __attribute__((unused)) bool medium_datei_echt(const char *p)
{
    static const char W[] = "/user/av_contents/";
    if (strncmp(p, W, sizeof W - 1) || strstr(p, "/../") || strstr(p, "/./")) return false;
    char t[1024]; size_t l = strlen(p);
    if (l >= sizeof t) return false;
    memcpy(t, p, l + 1);
    struct stat st;
    for (size_t i = sizeof W - 1; i <= l; i++) {
        if (i < l && t[i] != '/') continue;
        char c = t[i]; t[i] = 0;
        bool ok = lstat(t, &st) == 0 && !S_ISLNK(st.st_mode) && (i == l ? S_ISREG(st.st_mode) : S_ISDIR(st.st_mode));
        t[i] = c;
        if (!ok) return false;
    }
    return true;
}

/* --- Bilder und Videos: Sonys Löschdienst (libSceContentDelete), wie "Löschen" in der Mediengalerie ---
 * PS5-Test 01.11.2026 17:53/18:01 (PS5 Pro FW 12.00, Test-ELF start/archiv/test_medien.c als App PSCL00002): sceContentDeleteByPath mit dem
 * Pfad, wie er in Sonys Mediengalerie-Datenbank steht ("/av_contents/...", ohne /user) -> 0; Sony löschte Aufnahme, .meta/.dat,
 * Vorschaubild, leere Ordner und den Eintrag in der Mediengalerie - kein leerer Eintrag, kein Neustart, kein Neuaufbau.
 * Geht nur in einer App (als reines Programm lehnte die Initialisierung ab) - die Oberfläche läuft als App PSCL00002.
 * Öffentlich belegt: Funktionsnamen/NIDs und Heap-Größe an Stelle 8 (AnyPS5 docs/dev/debt/libSceContentDelete.md). */
#ifdef KERN_LOESCHEN
typedef struct { uint64_t vorne; uint64_t heap_groesse; uint8_t reserviert[48]; } cd_init_t;
static cd_init_t cd_init;                  /* statisch: bleibt gültig, auch wenn ein Aufruf hängen bleibt */
static void *cd_nach_pfad = NULL;          /* sceContentDeleteByPath */
static int cd_zustand = 0;                 /* 0 = noch nicht vorbereitet, 1 = bereit, -1 = nicht verfügbar (cd_grund) */
static char cd_grund_de[200], cd_grund_en[200];   /* Codex-Prüfung 373 (5): beide Sprachen, ausgegeben in der aktuellen */
#define cd_grund (SP_EN ? cd_grund_en : cd_grund_de)
static int cd_gestoert = 0;                /* ein Aufruf kam nicht zurück - in dieser Sitzung nicht mehr benutzen */
typedef struct { int (*f)(const void *); const void *arg; volatile int fertig; volatile int e; } cd_auftrag;
static void *cd_faden(void *x) { cd_auftrag *au = x; au->e = au->f(au->arg); au->fertig = 1; return NULL; }
/* jeder Aufruf in einem eigenen Faden mit Zeitgrenze (wie sony_rufe). 1 = fertig (*e), 0 = keine Antwort (Faden bleibt zurück) */
static int cd_rufe(void *f, const void *arg, int ms, int *e)
{
    if (cd_gestoert) return 0;
    cd_auftrag *au = calloc(1, sizeof *au);
    if (!au) { *e = -1; return 1; }
    au->f = (int (*)(const void *))f; au->arg = arg;
    pthread_t th;
    if (pthread_create(&th, NULL, cd_faden, au)) { free(au); *e = -1; return 1; }
    pthread_detach(th);
    for (int i = 0; i < ms / 100 && !au->fertig; i++) sony_warte(100);
    if (!au->fertig) { cd_gestoert = 1; klog_printf("PS5 Cleanup: Sonys Löschdienst (Mediengalerie) - keine Antwort nach %d ms\n", ms); return 0; }
    *e = au->e; free(au);
    return 1;
}
static bool cd_bereit(void)
{
    if (cd_zustand) return cd_zustand > 0;
    cd_zustand = -1;
    static const char *const LIB = "libSceContentDelete.sprx";
    (void)dlopen(LIB, RTLD_LAZY);
    uint32_t h = 0;
    int e = 0;
    void *init = NULL;
    if (kernel_dynlib_handle(-1, LIB, &h)) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos ließ sich nicht laden"); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos could not be loaded"); goto aus; }
    init = (void *)kernel_dynlib_resolve(-1, h, "zoxb0wEChEM");          /* sceContentDeleteInitialize */
    cd_nach_pfad = (void *)kernel_dynlib_resolve(-1, h, "qC3QW+AltHs");  /* sceContentDeleteByPath */
    if (!init || !cd_nach_pfad) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos: Funktionen nicht gefunden"); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos: functions not found"); goto aus; }
    memset(&cd_init, 0, sizeof cd_init); cd_init.heap_groesse = 0x4000;
    if (!cd_rufe(init, &cd_init, 10000, &e)) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos antwortet nicht (Vorbereitung, 10 s)"); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos does not respond (preparation, 10 s)"); goto aus; }
    if (e) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos lehnt ab (Vorbereitung 0x%08X)", (unsigned)e); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos refuses (preparation 0x%08X)", (unsigned)e); goto aus; }
    cd_zustand = 1;
    sony_log(SP_EN ? "Media Gallery: Sony's delete service ready" : "Mediengalerie: Sonys Löschdienst bereit");
    return true;
aus:
    sony_log(SP_EN ? "Media Gallery: %s" : "Mediengalerie: %s", cd_grund);
    return false;
}
#endif
static antwort medium_loeschen(arena *a, const char *pfad, bool nur_pruefen)
{
    if (pfad) {
        if (!zugriff_medium_pfad(pfad)) return sony_antwort(a, 550, SA("550 keine Aufnahme der Mediengalerie", "550 not a Media Gallery capture"));
        struct stat st;
        if (lstat(pfad, &st) != 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", strerror(errno)));
        if (!S_ISREG(st.st_mode)) return sony_antwort(a, 550, SA("550 keine normale Datei", "550 not a regular file"));
    }
#ifdef KERN_LOESCHEN
#ifdef HINTERGRUND   /* NEU 1.3 (Plan S5): bereit, wenn eine TV-App da ist (sie bereitet Sonys Dienst selbst vor) */
    /* NEU 1.9 (PS5-Test 15.12.2026): 409 = keine TV-App offen - kein Fehler, das Ende nennt den Weg (kern_rest_text) */
    if (!pfad) { char mg[600] = "";   /* Prüfung 719: 200 schnitt Russisch/Arabisch ab */ if (plattform_md_bereit && plattform_md_bereit(mg, sizeof mg)) return sony_antwort(a, 200, "200 OK");
                 /* Prüfung 679 (A-4): auch "meldet sich nicht mehr" (tv_stand 3) bleibt 409 - Schließen über das PS-Menü endet ohne Abmeldung,
                  * der Weg (App öffnen, noch einmal löschen) ist derselbe; ein Absturz der App steht ohnehin im Protokoll (tv_wache) */
                 return plattform_md_bereit ? sony_antwort(a, 409, a_fmt(a, "409 %s", mg)) : sony_antwort(a, 502, "502 no"); }
    if (nur_pruefen) return sony_antwort(a, 200, "200 OK");
#else
    /* Prüfung 677 (P3): cd_grund gibt es nur Deutsch/Englisch - in den anderen Sprachen "no", dann steht dort wie bisher der übersetzte allgemeine Satz */
    if (!pfad) return cd_bereit() ? sony_antwort(a, 200, "200 OK") : sony_antwort(a, 502, SP_SPRACHE > SP_ENG ? "502 no" : a_fmt(a, "502 %s", cd_grund));
    if (nur_pruefen) return sony_antwort(a, 200, "200 OK");
    if (cd_gestoert) return sony_antwort(a, 550, SA("550 Sonys Löschdienst hat in dieser Sitzung schon einmal nicht geantwortet", "550 Sony's delete service already failed to respond once in this session"));
    if (!cd_bereit()) return sony_antwort(a, 550, a_fmt(a, "550 %s", cd_grund));
#endif
    /* worauf gewartet wird (nur was es vorher gab): Aufnahme, .meta, .dat, Vorschaubild */
    const char *bl = strrchr(pfad, '/') + 1, *pk = strrchr(bl, '.');
    int sl = (int)(pk && pk > bl ? (size_t)(pk - pfad) : strlen(pfad));
    const char *beg[4] = { pfad, a_fmt(a, "%.*s.meta", sl, pfad), a_fmt(a, "%.*s.dat", sl, pfad), a_fmt(a, "/user/av_contents/thumbnails/%s.jxr", pfad + 18) };
    bool warten[4];
    for (int i = 0; i < 4; i++) warten[i] = da_lstat(beg[i]);
#ifdef HINTERGRUND   /* NEU 1.3 (Plan S5): Sonys Dienst geht nur in einer App - die TV-App ruft ihn auf */
    int e = 0; char mg[200] = "";
    int mr = plattform_md_auftrag ? plattform_md_auftrag(pfad + 5, &e, mg, sizeof mg) : 0;
    if (mr == 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", mg[0] ? mg : SA("keine TV-App", "no TV app")));
    if (mr == 2) return sony_antwort_art(a, 551, a_fmt(a, "551 %s", mg), ANTW_ANGENOMMEN);
    if (e == -1) return sony_antwort(a, 550, a_fmt(a, "550 %s", mg));
#else
    char *db = strdup(pfad + 5);                   /* "/av_contents/..." - so steht die Aufnahme in Sonys Mediengalerie-Datenbank */
    if (!db) return sony_antwort(a, 550, SA("550 kein Speicher", "550 out of memory"));
    int e = 0;
    if (!cd_rufe(cd_nach_pfad, db, 30000, &e)) return sony_antwort_art(a, 551, SA("551 Sonys Löschdienst antwortet nicht (30 s)", "551 Sony's delete service does not respond (30 s)"), ANTW_ANGENOMMEN);   /* db bleibt dem Faden; 551: evtl. schon angenommen */
    free(db);
#endif
    sony_log(SP_EN ? "Media Gallery: %s -> 0x%08X" : "Mediengalerie: %s -> 0x%08X", pfad + 5, (unsigned)e);
    /* NEU 1.4 (PS5-Test 29.11.2026 18:35/19:11, da_Chris86 19:14: "Sony kennt ja die eigenen Bilder jetzt nicht mehr"): per FTP
     * zurückkopierte Aufnahmen stehen nicht in Sonys Mediengalerie-Liste - Sony lehnt sie mit 0x809D5005 ab (wie die .ext-Begleitdatei,
     * Rückmeldung #53). Sony kennt die Datei nicht, also gibt es auch keinen Eintrag, der verwaist: PS5 Cleanup löscht sie selbst
     * (Aufnahme, .meta/.dat, Vorschaubild, leere Ordner bis zum Spiel-Ordner - wie Sony). Nur bei genau dieser Antwort. */
    if ((unsigned)e == 0x809D5005u) {
        int weg = 0, fehl = 0;
        /* Codex-Prüfung 586/587 (P2): nur die gewählte Aufnahme und ihre .meta/.dat im SELBEN Ordner (normale Dateien, kein Verweis);
         * das Vorschaubild in einem anderen Baum fasst PS5 Cleanup hier nicht an (es kann woanders eingebunden sein). Leere Ordner
         * nur auf dem Weg der Aufnahme: rmdir entfernt nur leere echte Ordner (Verknüpfung oder Einbindung schlägt fehl) */
        for (int i = 0; i < 3; i++) if (warten[i]) { if (medium_datei_echt(beg[i]) && unlink(beg[i]) == 0) weg++; else fehl++; }
        if (!da_lstat(pfad)) {
            const char *o = pfad;
            for (int z = 0; z < 2; z++) {   /* /user/av_contents/<art>/<App>/<Spiel>/<xyz>: <xyz> und <Spiel>, nie höher */
                const char *s = strrchr(o, '/'); if (!s || s == o) break;
                o = a_fmt(a, "%.*s", (int)(s - o), o);
                int st = 0; for (const char *q = o; *q; q++) if (*q == '/') st++;
                struct stat so;
                if (st < 5 || lstat(o, &so) != 0 || !S_ISDIR(so.st_mode) || rmdir(o) != 0) break;
            }
        }
        sony_log(SP_EN ? "Media Gallery: %s - not in Sony's list, deleted by PS5 Cleanup (%d files, %d failed)" : "Mediengalerie: %s - nicht in Sonys Liste, von PS5 Cleanup selbst gelöscht (%d Dateien, %d fehlgeschlagen)", pfad + 5, weg, fehl);
        /* Codex-Prüfung 586 (P2): die Aufnahme selbst ist weg - das zählt als gelöscht (übrige Begleitdateien stehen im Protokoll) */
        if (!da_lstat(pfad)) return sony_antwort(a, 200, "200 OK");
    }
    if (e) return sony_antwort(a, 550, a_fmt(a, SA("550 Sony hat abgelehnt (0x%08X)", "550 Sony refused (0x%08X)"), (unsigned)e));
    for (int s = 0; s < 30; s++) {                 /* Sony löscht danach selbst (PS5-Test: unter 1 s) */
        bool rest = false;
        for (int i = 0; i < 4; i++) if (warten[i] && da_lstat(beg[i])) rest = true;
        if (!rest) return sony_antwort(a, 200, "200 OK");
        sony_warte(1000);
    }
    sony_log(SP_EN ? "Media Gallery: %s - Sony accepted, but something is still there after 30 s" : "Mediengalerie: %s - Sony hat angenommen, nach 30 s ist aber noch etwas da", pfad);
    return sony_antwort_art(a, 551, SA("551 Sony hat angenommen, nach 30 s ist die Aufnahme aber noch nicht ganz weg - Sony löscht evtl. noch", "551 Sony accepted, but after 30 s the capture is not completely gone - Sony may still be deleting"), ANTW_ANGENOMMEN);
#else
    return pfad && !nur_pruefen ? sony_antwort(a, 550, SA("550 nicht eingebaut", "550 not built in")) : sony_antwort(a, 200, "200 OK");   /* Simulation: nur prüfen */
#endif
}

/* NEU 1.3 (Plan S5): die TV-App ruft Sonys Dienst für den Hintergrund auf (Pfad wie in Sonys Mediengalerie-Datenbank, "/av_contents/...") */
int plattform_md_ausfuehren(const char *db, char *grund, size_t gn)
{
    if (!db || strncmp(db, "/av_contents/", 13) || strstr(db, "/../")) { snprintf(grund, gn, "%s", SA("kein Pfad der Mediengalerie", "not a Media Gallery path")); return -1; }
#ifdef KERN_LOESCHEN
    if (cd_gestoert) { snprintf(grund, gn, "%s", SA("Sonys Löschdienst hat in dieser Sitzung schon einmal nicht geantwortet", "Sony's delete service already failed to respond once in this session")); return -1; }
    if (!cd_bereit()) { snprintf(grund, gn, "%s", cd_grund); return -1; }
    char *d = strdup(db); if (!d) { snprintf(grund, gn, "%s", SA("kein Speicher", "out of memory")); return -1; }
    int e = 0;
    if (!cd_rufe(cd_nach_pfad, d, 30000, &e)) { snprintf(grund, gn, "%s", SA("Sonys Löschdienst antwortet nicht (30 s)", "Sony's delete service does not respond (30 s)")); return -2; }   /* d bleibt dem Faden */
    free(d);
    snprintf(grund, gn, "Sony: 0x%08X", (unsigned)e);
    return e;
#else
    snprintf(grund, gn, "%s", SA("diese Fassung löscht nichts", "this version deletes nothing")); return -1;
#endif
}
/* --- Spielstände: Einträge aus Sonys Spielstand-Liste (savedata.db), Weg wie MacheteSVG (app/spielstand_db.c) ---
 * PS5-Test 01.11.2026 18:16 und 18:24 (start/archiv/test_spielstand.c, test_spielstand2.c): Eintrag gelöscht, danach die Dateien -> der
 * Spielstand verschwand aus der Liste, beim letzten Spielstand eines Spiels die ganze Gruppe; kein Neustart. Sonys eigene
 * Löschfunktion (sceSaveDataDelete) lehnte im Test ab. Freigabe da_Chris86 18:09 ("wenn wir einmalig die Datenbank anrühren müssen
 * für die Safe Games, dann ist es ja okay"). Nie, während das Spiel läuft oder der Spielstand eingebunden ist. */
/* 1 = in Benutzung (eingebunden oder ein Spiel mit dieser Kennung läuft), 0 = nein, -1 = nicht prüfbar */
static int spielstand_in_benutzung(const char *ordner, const char *titel, const char **wo)
{
    struct statfs *m = NULL;
    int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return -1;
    size_t ol = strlen(ordner), tl = strlen(titel);
    /* Prüfung 01.11.2026: ob ein Spiel läuft, lässt sich nur bei einer Spielkennung (AAAA12345) erkennen - sonst unklar */
    bool kennung = tl == 9;
    for (size_t i = 0; kennung && i < 9; i++) kennung = i < 4 ? (titel[i] >= 'A' && titel[i] <= 'Z') : (titel[i] >= '0' && titel[i] <= '9');
    if (!kennung) return -1;
    for (int i = 0; i < n; i++) {
        const char *von = m[i].f_mntfromname, *nach = m[i].f_mntonname;
        if (strncmp(von, ordner, ol) == 0 && (von[ol] == '/' || von[ol] == 0)) { *wo = nach; return 1; }
        /* Sandbox eines laufenden Spiels: /mnt/sandbox/<Kennung>_000/..., /mnt/sandbox/pfsmnt/<Kennung>-app0 - nur dort (ShadowMount
         * hängt Spiel-Abbilder dauerhaft unter /mnt/shadowmnt ein, das ist kein laufendes Spiel) */
        if (strncmp(nach, "/mnt/sandbox/", 13) == 0) for (const char *s = strstr(nach, titel); s; s = strstr(s + 1, titel))
            if ((s == nach || s[-1] == '/') && (s[tl] == '_' || s[tl] == '-' || s[tl] == '/' || s[tl] == 0)) { *wo = nach; return 1; }
    }
    return 0;
}
/* NEU 1.9 (16.12.2026, Sichern und Wiederherstellen): Zeilen aus Sonys Listen holen (sql = NULL) bzw. wieder eintragen - Weg wie
 * spielstand_db_austragen (app/spielstand_db.c sicherung_db_*); nur in Fassungen mit KERN_LOESCHEN */
static antwort sicherung_db(arena *a, const char *art, const char *db, const char *schluessel, const char *sql)
{
#ifdef KERN_LOESCHEN   /* spielstand_db.c (eigene SQLite) ist nur in den echten Fassungen dabei; die anderen greifen nie wirklich zu */
    char grund[300] = ""; int zeilen = 0;
    const char *an = strncmp(art, "aufnahme", 8) ? art : "aufnahme";   /* 2.0: "aufnahme@<Kennung>" - die Kennung gehört nicht ins Protokoll */
    if (!sql) {
        char *t = NULL;
        if (sicherung_db_zeilen(db, art, schluessel, &t, &zeilen, grund, sizeof grund) != 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
        antwort r = sony_antwort(a, 200, a_fmt(a, "200 %d\n%s", zeilen, t ? t : ""));
        free(t);
        return r;
    }
    if (sicherung_db_eintragen(db, art, schluessel, sql, &zeilen, grund, sizeof grund) != 0) {
        sony_log(SP_EN ? "Sony's list %s (%s): %s" : "Sonys Liste %s (%s): %s", schluessel, an, grund);
        return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    }
    if (grund[0]) {   /* NEU 1.9 (Prüfung 719 P2-4): nichts geändert, aber nicht vollständig */
        sony_log(SP_EN ? "Sony's list %s (%s): %s" : "Sonys Liste %s (%s): %s", schluessel, an, grund);
        return sony_antwort(a, 200, a_fmt(a, "200 0 TEIL %s", grund));
    }
    sony_log(SP_EN ? "Sony's list %s (%s): %d row(s) added back" : "Sonys Liste %s (%s): %d Zeile(n) wieder eingetragen", schluessel, an, zeilen);
    return sony_antwort(a, 200, a_fmt(a, "200 %d", zeilen));
#else
    (void)art; (void)db; (void)schluessel; (void)sql;
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
static antwort spielstand_austragen(arena *a, const char *ordner, bool nur_pruefen)
{
    if (!ordner) return sony_antwort(a, 200, "200 OK");
    char benutzer[9], titel[65]; bool prospero = false;
    if (!zugriff_spielstand_pfad(ordner, benutzer, &prospero, titel)) return sony_antwort(a, 550, SA("550 kein Spielstand-Ordner", "550 not a saved data folder"));
    const char *db = a_fmt(a, "/system_data/%s/%s/db/user/savedata.db", prospero ? "savedata_prospero" : "savedata", benutzer);
    struct stat st;
    if (stat(db, &st) != 0 || !S_ISREG(st.st_mode)) return sony_antwort(a, 550, a_fmt(a, SA("550 Sonys Spielstand-Liste %s nicht gefunden - ohne sie wird nichts gelöscht", "550 Sony's saved data list %s not found - without it nothing is deleted"), db));
    const char *wo = "";
    int b = spielstand_in_benutzung(ordner, titel, &wo);
    if (b > 0) return sony_antwort_art(a, 550, a_fmt(a, SA("550 der Spielstand ist gerade in Benutzung (%s) - erst das Spiel schließen", "550 the saved data is in use right now (%s) - close the game first"), wo), strncmp(wo, "/mnt/sandbox/", 13) == 0 ? ANTW_SPIEL_OFFEN : 0);   /* 1.9 (#2018): ANTW_SPIEL_OFFEN nur in der Sandbox eines Spiels (Prüfung 678 P3-2) */
    if (b < 0) return sony_antwort(a, 550, SA("550 ob das Spiel gerade läuft, ließ sich nicht prüfen - nichts gelöscht", "550 whether the game is running could not be checked - nothing deleted"));
    if (nur_pruefen) return sony_antwort(a, 200, "200 OK");
#ifdef KERN_LOESCHEN
    /* 02.11.2026 (da_Chris86 15:44): ohne Sicherung - auf dem USB-Stick nur das Protokoll. Geändert wird nach Prüfung, alles oder nichts. */
    char grund[300] = ""; int zeilen = 0;
    int r = spielstand_db_austragen(db, titel, &zeilen, grund, sizeof grund);
    if (r != 0) { sony_log(SP_EN ? "Sony's saved data list %s (%s): %s" : "Spielstand-Liste %s (%s): %s", titel, prospero ? "PS5" : "PS4", grund); return sony_antwort(a, 550, a_fmt(a, "550 %s", grund)); }
    sony_log(SP_EN ? "Sony's saved data list %s (%s): %d entr(y/ies) removed" : "Spielstand-Liste %s (%s): %d Eintrag/Einträge ausgetragen", titel, prospero ? "PS5" : "PS4", zeilen);
    if (zeilen == 0) {   /* Prüfung 01.11.2026: keine Einträge - liegen trotzdem Spielstände im Ordner, ist die Zuordnung unklar */
        DIR *dd = opendir(ordner);
        if (!dd) return sony_antwort(a, 550, SA("550 Spielstand-Ordner nicht lesbar - nichts gelöscht", "550 saved data folder not readable - nothing deleted"));
        int sd = 0; struct dirent *de;
        while ((de = readdir(dd)) != NULL) if (strncmp(de->d_name, "sdimg_", 6) == 0) sd++;
        closedir(dd);
        /* 1.3 (Rückmeldung #66, da_Chris86 20.11.2026 17:47 "alles einbauen"): bis 1.2 blieben solche Spielstände als "unklar" stehen. Sonys
         * Liste (savedata.db dieses Benutzers, Spalte title_id = Ordnername) führt sie nicht - Sony kennt sie nicht (z. B. von einem Programm
         * hineinkopiert, YouTube-Spielstände von Y2JB). Werden die Dateien gelöscht, bleibt in der Liste nichts zurück. */
        if (sd > 0)
            sony_log(SP_EN ? "Sony's saved data list %s: %d saved data file(s) without an entry - Sony does not know them, the files are deleted" : "Spielstand-Liste %s: %d Spielstand-Datei(en) ohne Eintrag - Sony kennt sie nicht, die Dateien werden gelöscht", titel, sd);
    }
    return sony_antwort(a, 200, a_fmt(a, SA("200 %d Einträge ausgetragen", "200 %d entries removed"), zeilen));
#else
    return sony_antwort(a, 550, SA("550 nicht eingebaut", "550 not built in"));   /* Simulation: nur prüfen */
#endif
}

/* --- NEU 1.9 (16.12.2026): PS4-Spiel aus der Spiele-Liste im Trophäen-Gesamtzähler austragen (zugriff.h "SITE PS4TR") ---
 * Erprobt auf der Testkonsole .102 (FW 13.60) mit Claude Arbeit/_werkzeuge/ps5_tropmnt/trop5.c: Heavy Rain (0 %) ausgetragen, Fortschritt und
 * Liste gelöscht - die Trophäen-Übersicht lädt, L.A. Noire öffnet; ein danach gestartetes PS4-Spiel (Driveclub) hängte die PS5 sauber an.
 * Weg wie ps5upload (phantomptr, runtime.c save_open) und PS5Save (heni0xyz): den Schlüssel (sealedkey) entsiegelt /dev/pfsmgr (ioctl
 * 0xc0845302), eine KOPIE des Abbilds unter /data wird mit sceFsMountSaveData (libSceFsInternalForVsh, zur Laufzeit geladen) eingehängt -
 * Einhängen am Original scheitert, und so bleibt das Original unberührt, bis die geprüfte Kopie es in einem Schritt (rename) ersetzt.
 * Seit 16.12.2026 auch mit erspielten Trophäen (Driveclub auf der .102, 1x Silber + 3x Bronze): sie werden in der Liste (Summe je Stufe)
 * und in trpsummary.dat abgezogen - beides muss vorher zusammenpassen und zum Fortschritt des Spiels, sonst wird nichts geändert. */
#include <dlfcn.h>
typedef struct { uint8_t reserved; char *budgetid; } p4_mount_opt;
typedef struct { uint8_t dummy; } p4_umount_opt;
static int (*p4_init_mount)(p4_mount_opt *);
static int (*p4_mount)(p4_mount_opt *, const char *, const char *, uint8_t *);
static int (*p4_init_umount)(p4_umount_opt *);
static int (*p4_umount)(p4_umount_opt *, const char *, int, int);
static int p4_zustand = 0;   /* 0 = nicht versucht, 1 = bereit, -1 = nicht verfügbar */
static bool p4_bereit(void)
{
    if (p4_zustand) return p4_zustand > 0;
    p4_zustand = -1;
    void *h = dlopen("libSceFsInternalForVsh.sprx", RTLD_LAZY);
    if (!h) return false;
    p4_init_mount = (int (*)(p4_mount_opt *))dlsym(h, "sceFsInitMountSaveDataOpt");
    p4_mount = (int (*)(p4_mount_opt *, const char *, const char *, uint8_t *))dlsym(h, "sceFsMountSaveData");
    p4_init_umount = (int (*)(p4_umount_opt *))dlsym(h, "sceFsInitUmountSaveDataOpt");
    p4_umount = (int (*)(p4_umount_opt *, const char *, int, int))dlsym(h, "sceFsUmountSaveData");
    if (!p4_init_mount || !p4_mount || !p4_init_umount || !p4_umount) return false;
    struct stat st;
    if (stat("/dev/pfsmgr", &st) != 0) return false;
    p4_zustand = 1;
    return true;
}
/* gerade von der PS5 geöffnet? (Trophäen-Menü oder laufendes PS4-Spiel hängen unter /mnt/pfs/trophy/<Konto>/ ein) 1 = ja, 0 = nein, -1 = unklar */
static int p4_belegt(const char *konto)
{
    struct statfs *m = NULL;
    int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return -1;
    char p[64]; snprintf(p, sizeof p, "/mnt/pfs/trophy/%s/", konto);
    size_t pl = strlen(p);
    for (int i = 0; i < n; i++) if (strncmp(m[i].f_mntonname, p, pl) == 0) return 1;
    return 0;
}
#ifdef KERN_LOESCHEN
#define P4_ARBEIT "/user/data/ps5cleanup_ps4tr"
#define P4_MP "/mnt/pfs/ps5cleanup_ps4tr"
static int p4_kopiere(const char *von, const char *nach)
{
    int fi = open(von, O_RDONLY | O_NOFOLLOW); if (fi < 0) return -1;   /* P2-2: keine Verknuepfung folgen */
    int fo = open(nach, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0755); if (fo < 0) { close(fi); return -1; }
    static char buf[1 << 16]; ssize_t r; int ok = 0;
    while ((r = read(fi, buf, sizeof buf)) > 0) if (write(fo, buf, (size_t)r) != r) { ok = -1; break; }
    if (r < 0) ok = -1;
    if (fsync(fo) != 0) ok = -1;
    close(fi); if (close(fo) != 0) ok = -1;
    return ok;
}
/* ganze Datei lesen (höchstens max), NULL = nicht lesbar */
static unsigned char *p4_lies(const char *p, size_t max, size_t *n)
{
    int fd = open(p, O_RDONLY | O_NOFOLLOW); if (fd < 0) return NULL;   /* P2-2: keine Verknuepfung folgen */
    struct stat st; if (fstat(fd, &st) != 0 || st.st_size <= 0 || (size_t)st.st_size > max) { close(fd); return NULL; }
    unsigned char *d = malloc((size_t)st.st_size); size_t g = 0;
    while (d && g < (size_t)st.st_size) { ssize_t r = read(fd, d + g, (size_t)st.st_size - g); if (r <= 0) break; g += (size_t)r; }
    close(fd);
    if (!d || g != (size_t)st.st_size) { free(d); return NULL; }
    *n = g; return d;
}
/* Kopie von <ordner>/trophy.img (+ sealedkey) nach P4_ARBEIT/<name>.img einhängen; true = eingehängt unter P4_MP */
static bool p4_einhaengen(const char *ordner, const char *name, char *grund, size_t gl)
{
    char q[300], z[300], kz[300];
    mkdir(P4_ARBEIT, 0777);
    snprintf(q, sizeof q, "%s/trophy.img", ordner); snprintf(z, sizeof z, P4_ARBEIT "/%s.img", name);
    if (p4_kopiere(q, z) != 0) { snprintf(grund, gl, SA("Kopie von %s nicht möglich (%s)", "copy of %s not possible (%s)"), q, strerror(errno)); return false; }
    snprintf(q, sizeof q, "%s/sealedkey", ordner); snprintf(kz, sizeof kz, P4_ARBEIT "/%s.key", name);
    if (p4_kopiere(q, kz) != 0) { snprintf(grund, gl, SA("Kopie von %s nicht möglich (%s)", "copy of %s not possible (%s)"), q, strerror(errno)); return false; }
    uint8_t *d = calloc(1, 0x100); uint8_t key[32];
    int fd = open(kz, O_RDONLY);
    bool ok = d && fd >= 0 && read(fd, d, 0x60) == 0x60;
    if (fd >= 0) close(fd);
    int pm = ok ? open("/dev/pfsmgr", O_RDWR) : -1;
    ok = ok && pm >= 0 && ioctl(pm, 0xc0845302, d) >= 0;
    if (pm >= 0) close(pm);
    if (!ok) { free(d); snprintf(grund, gl, SA("Schlüssel des Trophäen-Abbilds nicht lesbar", "key of the trophy image not readable")); return false; }
    memcpy(key, d + 0x60, 32); free(d);
    mkdir("/mnt/pfs", 0777); mkdir(P4_MP, 0777);
    /* das Einhängen spricht über eine Leitung mit einem Dienst der PS5 - SIGPIPE muss dafür auf Standard stehen (ps5upload sigpipe_guard.h) */
    sigset_t s, alt_maske; sigemptyset(&s); sigaddset(&s, SIGPIPE);
    pthread_sigmask(SIG_UNBLOCK, &s, &alt_maske);
    void (*alt)(int) = signal(SIGPIPE, SIG_DFL);
    p4_mount_opt mo; memset(&mo, 0, sizeof mo); p4_init_mount(&mo); mo.budgetid = "system";
    int r = p4_mount(&mo, z, P4_MP, key);
    signal(SIGPIPE, alt); pthread_sigmask(SIG_SETMASK, &alt_maske, NULL);
    memset(key, 0, sizeof key);
    if (r < 0) { snprintf(grund, gl, SA("Trophäen-Abbild ließ sich nicht öffnen (0x%08X)", "trophy image could not be opened (0x%08X)"), (unsigned)r); rmdir(P4_MP); return false; }
    return true;
}
static bool p4_aushaengen(void)
{
    sync();
    p4_umount_opt uo; memset(&uo, 0, sizeof uo); p4_init_umount(&uo);
    int r = p4_umount(&uo, P4_MP, 0, 0);
    if (r < 0) r = p4_umount(&uo, P4_MP, 0, 1);
    rmdir(P4_MP);
    return r >= 0;
}
static void p4_aufraeumen(void)
{
    static const char *const n[4] = { P4_ARBEIT "/spiel.img", P4_ARBEIT "/spiel.key", P4_ARBEIT "/liste.img", P4_ARBEIT "/liste.key" };
    for (int i = 0; i < 4; i++) unlink(n[i]);
    rmdir(P4_ARBEIT);
}
/* Rechte wie PS5Save (heni0xyz, SAVE_AUTHID) nur für die Dauer des Austragens */
typedef struct { uint64_t authid; uint8_t caps[16]; intptr_t jaildir; } p4_rechte;
static void p4_rechte_holen(p4_rechte *alt)
{
    pid_t pid = getpid();
    alt->authid = kernel_get_ucred_authid(pid);
    memset(alt->caps, 0, sizeof alt->caps); kernel_get_ucred_caps(pid, alt->caps);
    alt->jaildir = kernel_get_proc_jaildir(pid);
    kernel_set_proc_jaildir(pid, 0);
    uint8_t caps[16]; memset(caps, 0xFF, sizeof caps);
    kernel_set_ucred_caps(pid, caps);
    kernel_set_ucred_authid(pid, 0x4800000000000010ULL);
}
static void p4_rechte_zurueck(const p4_rechte *alt)
{
    pid_t pid = getpid();
    for (int i = 0; i < 3 && kernel_get_ucred_authid(pid) != alt->authid; i++) kernel_set_ucred_authid(pid, alt->authid);
    kernel_set_ucred_caps(pid, alt->caps);
    kernel_set_proc_jaildir(pid, alt->jaildir);
}
/* Datei neben dem Original schreiben, Besitzer und Rechte übernehmen; 0 = bereit unter <orig>.ps5c (dann umbenennen), -1 = nein */
static int p4_daneben(const char *orig, const char *tmp, const void *inhalt, size_t n)
{
    struct stat ost;
    if (stat(orig, &ost) != 0) return -1;
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return -1;
    bool ok = write(fd, inhalt, n) == (ssize_t)n && fsync(fd) == 0;
    if (close(fd) != 0) ok = false;
    if (!ok || chown(tmp, ost.st_uid, ost.st_gid) != 0 || chmod(tmp, ost.st_mode & 07777) != 0) { unlink(tmp); return -1; }
    return 0;
}
static antwort p4_austragen_innen(arena *a, const char *ordner, const char *konto, const char *npwr)
{
    char grund[300] = "";
    char liste[120]; snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto);
    /* 1. Fortschritt des Spiels: erspielte Trophäen je Stufe (NEU 16.12.2026: auch mit erspielten Trophäen - sie werden abgezogen) */
    if (!p4_einhaengen(ordner, "spiel", grund, sizeof grund)) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    size_t n = 0; unsigned char *d = p4_lies(P4_MP "/TRPTITLE.DAT", 1 << 20, &n);
    int stufen[4]; const char *g = NULL;
    int erspielt = d ? kern_trptitle_erspielt(d, n, stufen, &g) : -1;
    free(d);
    if (!p4_aushaengen()) return sony_antwort(a, 550, SA("550 Fortschritt des Spiels ließ sich nicht wieder schließen - nichts geändert", "550 the game's progress could not be closed again - nothing changed"));
    if (erspielt < 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Fortschritt des Spiels nicht lesbar (%s) - nichts geändert", "550 the game's progress is not readable (%s) - nothing changed"), g ? g : "TRPTITLE.DAT"));
    /* 2. Zusammenfassung (trpsummary.dat): mit erspielten Trophäen muss sie lesbar sein und zur Liste passen */
    char spfad[160], stmp[170]; snprintf(spfad, sizeof spfad, "%s/trpsummary.dat", liste); snprintf(stmp, sizeof stmp, "%s/trpsummary.dat.ps5c", liste);
    size_t sn = 0; unsigned char *sd = p4_lies(spfad, 4096, &sn);
    int sw[4] = { 0, 0, 0, 0 };
    int sok = sd ? kern_trpsummary_werte(sd, sn, sw) : -1;
    free(sd);
    if (erspielt > 0 && sok != 1) return sony_antwort(a, 550, SA("550 Zusammenfassung der PS4-Trophäen (trpsummary.dat) nicht lesbar - nichts geändert", "550 summary of the PS4 trophies (trpsummary.dat) not readable - nothing changed"));
    /* 3. Spiele-Liste: Kopie öffnen, Eintrag entfernen und Trophäen abziehen, nachlesen */
    if (!p4_einhaengen(liste, "liste", grund, sizeof grund)) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    d = p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n);
    if (!d) { p4_aushaengen(); return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele nicht lesbar - nichts geändert", "550 list of PS4 games not readable - nothing changed")); }
    size_t neu = n; g = NULL;
    int alt[4] = { 0, 0, 0, 0 };
    int r = kern_trpuser_austragen(d, n, npwr, stufen, alt, &neu, &g);
    if (r == 1 && sok == 1 && memcmp(alt, sw, sizeof alt) != 0) { r = -1; g = SA("Liste und Zusammenfassung der PS4-Trophäen zählen verschieden", "list and summary of the PS4 trophies count differently"); }
    if (r <= 0) {
        free(d);
        if (!p4_aushaengen()) return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele ließ sich nicht wieder schließen - nichts geändert", "550 list of PS4 games could not be closed again - nothing changed"));
        if (r == 0) return sony_antwort(a, 200, SA("200 0 - das Spiel stand nicht in der Liste", "200 0 - the game was not in the list"));
        return sony_antwort(a, 550, a_fmt(a, SA("550 %s - nichts geändert", "550 %s - nothing changed"), g ? g : ""));
    }
    int fd = open(P4_MP "/TRPUSER.DAT", O_WRONLY | O_TRUNC);
    bool ok = fd >= 0 && write(fd, d, neu) == (ssize_t)neu && fsync(fd) == 0;
    if (fd >= 0 && close(fd) != 0) ok = false;
    size_t n2 = 0; unsigned char *d2 = ok ? p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n2) : NULL;
    ok = ok && d2 && n2 == neu && memcmp(d2, d, neu) == 0;
    free(d); free(d2);
    if (!p4_aushaengen() || !ok) return sony_antwort(a, 550, SA("550 geänderte Liste ließ sich nicht sicher schreiben - nichts geändert", "550 the changed list could not be written safely - nothing changed"));
    /* 4. neue Zusammenfassung vorbereiten (nur wenn sich etwas ändert), dann beide Originale je in einem Schritt ersetzen (rename) */
    bool sneu = erspielt > 0;
    if (sneu) {
        int nw[4]; char txt[200];
        for (int s = 0; s < 4; s++) nw[s] = sw[s] - stufen[s];
        int l = kern_trpsummary_text(nw, txt, sizeof txt);
        if (l < 0 || p4_daneben(spfad, stmp, txt, (size_t)l) != 0) return sony_antwort(a, 550, SA("550 neue Zusammenfassung ließ sich nicht vorbereiten - nichts geändert", "550 the new summary could not be prepared - nothing changed"));
    }
    char orig[160], tmp[170];
    snprintf(orig, sizeof orig, "%s/trophy.img", liste); snprintf(tmp, sizeof tmp, "%s/trophy.img.ps5c", liste);
    struct stat ost;
    if (stat(orig, &ost) != 0 || p4_kopiere(P4_ARBEIT "/liste.img", tmp) != 0) { unlink(tmp); if (sneu) unlink(stmp); return sony_antwort(a, 550, SA("550 geänderte Liste ließ sich nicht neben das Original legen - nichts geändert", "550 the changed list could not be placed next to the original - nothing changed")); }
    if (chown(tmp, ost.st_uid, ost.st_gid) != 0 || chmod(tmp, ost.st_mode & 07777) != 0 || rename(tmp, orig) != 0) {
        unlink(tmp); if (sneu) unlink(stmp); return sony_antwort(a, 550, SA("550 Original ließ sich nicht ersetzen - nichts geändert", "550 the original could not be replaced - nothing changed"));
    }
    if (sneu && rename(stmp, spfad) != 0) {   /* Liste schon ersetzt - sehr unwahrscheinlich, aber ehrlich melden */
        unlink(stmp);
        sony_log(SP_EN ? "PS4 trophies: %s removed from the list (%s), but trpsummary.dat could not be updated" : "PS4-Trophäen: %s aus der Liste ausgetragen (%s), aber trpsummary.dat ließ sich nicht anpassen", npwr, konto);
        return sony_antwort(a, 550, SA("550 Spiel ausgetragen, aber die Zusammenfassung ließ sich nicht anpassen", "550 game removed, but the summary could not be updated"));
    }
    sony_log(SP_EN ? "PS4 trophies: %s removed from the list of PS4 games (%s), %d earned trophies deducted (platinum %d, gold %d, silver %d, bronze %d)"
                   : "PS4-Trophäen: %s aus der Liste der PS4-Spiele ausgetragen (%s), %d erspielte Trophäen abgezogen (Platin %d, Gold %d, Silber %d, Bronze %d)",
             npwr, konto, erspielt, stufen[0], stufen[1], stufen[2], stufen[3]);
    return sony_antwort(a, 200, SA("200 1 Spiel ausgetragen", "200 1 game removed"));
}
#endif
static antwort ps4tr_austragen(arena *a, const char *ordner, bool nur_pruefen)
{
    if (!ordner) return p4_bereit() ? sony_antwort(a, 200, "200 OK") : sony_antwort(a, 502, "502 no");
    char konto[9], npwr[13];
    if (!zugriff_ps4tr_pfad(ordner, konto, npwr)) return sony_antwort(a, 550, SA("550 kein Trophäen-Fortschritt eines PS4-Spiels", "550 not the trophy progress of a PS4 game"));
    if (!p4_bereit()) return sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"));
    char p[160]; struct stat st;
    snprintf(p, sizeof p, "%s/trophy.img", ordner);
    if (stat(p, &st) != 0) return sony_antwort(a, 550, SA("550 Fortschritt des Spiels nicht gefunden", "550 the game's progress was not found"));
    snprintf(p, sizeof p, "/user/home/%s/trophy/data/sce_trop/trophy.img", konto);
    bool liste_da = stat(p, &st) == 0;
    int b = p4_belegt(konto);
    if (b > 0) return sony_antwort(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"));
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert", "550 whether the trophies are open could not be checked - nothing changed"));
    if (nur_pruefen) return sony_antwort(a, 200, "200 OK");
    if (!liste_da) return sony_antwort(a, 200, SA("200 0 - kein Trophäen-Gesamtzähler", "200 0 - no trophy totals"));   /* ohne Liste ist nichts auszutragen */
#ifdef KERN_LOESCHEN
    p4_rechte alt; p4_rechte_holen(&alt);
    antwort r = p4_austragen_innen(a, ordner, konto, npwr);
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    return r;
#else
    return sony_antwort(a, 550, SA("550 nicht eingebaut", "550 not built in"));   /* Simulation: nur prüfen */
#endif
}

/* NEU 1.9 (Sichern und Wiederherstellen): Eintrag des Spiels in der Spiele-Liste holen bzw. wieder eintragen (Gegenstück zu
 * p4_austragen_innen, gleiche Schritte und Prüfungen) */
#ifdef KERN_LOESCHEN
static int p4_hexwert(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static antwort p4_eintrag_holen(arena *a, const char *konto, const char *npwr)
{
    char grund[300] = "", liste[120]; snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto);
    if (!p4_einhaengen(liste, "liste", grund, sizeof grund)) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    size_t n = 0; unsigned char *d = p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n);
    unsigned char e[0x110]; const char *g = NULL;
    int r = d ? kern_trpuser_eintrag(d, n, npwr, e, sizeof e, &g) : -1;
    free(d);
    if (!p4_aushaengen()) return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele ließ sich nicht wieder schließen", "550 list of PS4 games could not be closed again"));
    if (r < 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", g ? g : SA("Liste der PS4-Spiele nicht lesbar", "list of PS4 games not readable")));
    if (r == 0) return sony_antwort(a, 200, "200 -");
    char h[2 * sizeof e + 8]; int l = snprintf(h, sizeof h, "200 ");
    for (size_t i = 0; i < sizeof e; i++) l += snprintf(h + l, sizeof h - (size_t)l, "%02x", e[i]);
    return sony_antwort(a, 200, a_fmt(a, "%s", h));
}
static antwort p4_eintragen_innen(arena *a, const char *ordner, const char *konto, const char *npwr, const unsigned char *e)
{
    char grund[300] = "";
    char liste[120]; snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto);
    /* 1. der zurückgeholte Fortschritt des Spiels muss zum Eintrag passen (gleich viele erspielte Trophäen je Stufe) */
    if (!p4_einhaengen(ordner, "spiel", grund, sizeof grund)) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    size_t n = 0; unsigned char *d = p4_lies(P4_MP "/TRPTITLE.DAT", 1 << 20, &n);
    int stufen[4]; const char *g = NULL;
    int erspielt = d ? kern_trptitle_erspielt(d, n, stufen, &g) : -1;
    free(d);
    if (!p4_aushaengen()) return sony_antwort(a, 550, SA("550 Fortschritt des Spiels ließ sich nicht wieder schließen - nichts geändert", "550 the game's progress could not be closed again - nothing changed"));
    if (erspielt < 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Fortschritt des Spiels nicht lesbar (%s) - nichts geändert", "550 the game's progress is not readable (%s) - nothing changed"), g ? g : "TRPTITLE.DAT"));
    for (int s = 0; s < 4; s++) {
        unsigned w = (unsigned)e[0xB0 + 4 * s] << 24 | (unsigned)e[0xB1 + 4 * s] << 16 | (unsigned)e[0xB2 + 4 * s] << 8 | e[0xB3 + 4 * s];
        if ((int)w != stufen[s]) return sony_antwort(a, 550, SA("550 gesicherter Eintrag passt nicht zum Fortschritt des Spiels - nichts geändert", "550 the saved entry does not match the game's progress - nothing changed"));
    }
    /* 2. Zusammenfassung lesen */
    char spfad[160], stmp[170]; snprintf(spfad, sizeof spfad, "%s/trpsummary.dat", liste); snprintf(stmp, sizeof stmp, "%s/trpsummary.dat.ps5c", liste);
    size_t sn = 0; unsigned char *sd = p4_lies(spfad, 4096, &sn);
    int sw[4] = { 0, 0, 0, 0 };
    int sok = sd ? kern_trpsummary_werte(sd, sn, sw) : -1;
    free(sd);
    if (erspielt > 0 && sok != 1) return sony_antwort(a, 550, SA("550 Zusammenfassung der PS4-Trophäen (trpsummary.dat) nicht lesbar - nichts geändert", "550 summary of the PS4 trophies (trpsummary.dat) not readable - nothing changed"));
    /* 3. Spiele-Liste: Kopie öffnen, Eintrag anhängen und Trophäen dazuzählen, nachlesen */
    if (!p4_einhaengen(liste, "liste", grund, sizeof grund)) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    d = p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n);
    unsigned char *neu_d = d ? realloc(d, n + 0x110) : NULL;
    if (!neu_d) { free(d); p4_aushaengen(); return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele nicht lesbar - nichts geändert", "550 list of PS4 games not readable - nothing changed")); }
    d = neu_d;
    size_t neu = n; g = NULL;
    int alt[4] = { 0, 0, 0, 0 }, plus[4] = { 0, 0, 0, 0 };
    int r = kern_trpuser_eintragen(d, n, n + 0x110, e, 0x110, plus, alt, &neu, &g);
    if (r == 1 && sok == 1 && memcmp(alt, sw, sizeof alt) != 0) { r = -1; g = SA("Liste und Zusammenfassung der PS4-Trophäen zählen verschieden", "list and summary of the PS4 trophies count differently"); }
    if (r == 1 && memcmp(d + n + 0x10, npwr, 12) != 0) { r = -1; g = SA("gesicherter Eintrag gehört zu einem anderen Spiel", "saved entry belongs to another game"); }
    if (r <= 0) {
        free(d);
        if (!p4_aushaengen()) return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele ließ sich nicht wieder schließen - nichts geändert", "550 list of PS4 games could not be closed again - nothing changed"));
        if (r == 0) return sony_antwort(a, 200, SA("200 0 - das Spiel steht schon in der Liste", "200 0 - the game is already in the list"));
        return sony_antwort(a, 550, a_fmt(a, SA("550 %s - nichts geändert", "550 %s - nothing changed"), g ? g : ""));
    }
    int fd = open(P4_MP "/TRPUSER.DAT", O_WRONLY | O_TRUNC);
    bool ok = fd >= 0 && write(fd, d, neu) == (ssize_t)neu && fsync(fd) == 0;
    if (fd >= 0 && close(fd) != 0) ok = false;
    size_t n2 = 0; unsigned char *d2 = ok ? p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n2) : NULL;
    ok = ok && d2 && n2 == neu && memcmp(d2, d, neu) == 0;
    free(d); free(d2);
    if (!p4_aushaengen() || !ok) return sony_antwort(a, 550, SA("550 geänderte Liste ließ sich nicht sicher schreiben - nichts geändert", "550 the changed list could not be written safely - nothing changed"));
    /* 4. neue Zusammenfassung vorbereiten, dann beide Originale je in einem Schritt ersetzen (rename) */
    bool sneu = erspielt > 0;
    if (sneu) {
        int nw[4]; char txt[200];
        for (int s = 0; s < 4; s++) nw[s] = sw[s] + plus[s];
        int l = kern_trpsummary_text(nw, txt, sizeof txt);
        if (l < 0 || p4_daneben(spfad, stmp, txt, (size_t)l) != 0) return sony_antwort(a, 550, SA("550 neue Zusammenfassung ließ sich nicht vorbereiten - nichts geändert", "550 the new summary could not be prepared - nothing changed"));
    }
    char orig[160], tmp[170];
    snprintf(orig, sizeof orig, "%s/trophy.img", liste); snprintf(tmp, sizeof tmp, "%s/trophy.img.ps5c", liste);
    struct stat ost;
    if (stat(orig, &ost) != 0 || p4_kopiere(P4_ARBEIT "/liste.img", tmp) != 0) { unlink(tmp); if (sneu) unlink(stmp); return sony_antwort(a, 550, SA("550 geänderte Liste ließ sich nicht neben das Original legen - nichts geändert", "550 the changed list could not be placed next to the original - nothing changed")); }
    if (chown(tmp, ost.st_uid, ost.st_gid) != 0 || chmod(tmp, ost.st_mode & 07777) != 0 || rename(tmp, orig) != 0) {
        unlink(tmp); if (sneu) unlink(stmp); return sony_antwort(a, 550, SA("550 Original ließ sich nicht ersetzen - nichts geändert", "550 the original could not be replaced - nothing changed"));
    }
    if (sneu && rename(stmp, spfad) != 0) {
        unlink(stmp);
        sony_log(SP_EN ? "PS4 trophies: %s added back to the list (%s), but trpsummary.dat could not be updated" : "PS4-Trophäen: %s wieder in die Liste eingetragen (%s), aber trpsummary.dat ließ sich nicht anpassen", npwr, konto);
        return sony_antwort(a, 550, SA("550 Spiel eingetragen, aber die Zusammenfassung ließ sich nicht anpassen", "550 game added, but the summary could not be updated"));
    }
    sony_log(SP_EN ? "PS4 trophies: %s added back to the list of PS4 games (%s), %d earned trophies added (platinum %d, gold %d, silver %d, bronze %d)"
                   : "PS4-Trophäen: %s wieder in die Liste der PS4-Spiele eingetragen (%s), %d erspielte Trophäen dazugezählt (Platin %d, Gold %d, Silber %d, Bronze %d)",
             npwr, konto, erspielt, plus[0], plus[1], plus[2], plus[3]);
    return sony_antwort(a, 200, SA("200 1 Spiel eingetragen", "200 1 game added"));
}
#endif
/* NEU 1.9 (19.12.2026 "ergänzen, nicht ersetzen", Prüfung 700): fehlenden Gesamtzähler aus der Sicherung einsetzen. Gearbeitet wird an
 * einer KOPIE des gesicherten Abbilds (p4_einhaengen kopiert es nach P4_ARBEIT): Liste auf die Spiele kürzen, deren Fortschritt da ist,
 * nachlesen, aushängen. Erst dann werden trpsummary.dat, sealedkey und zuletzt trophy.img neben das Ziel geschrieben und nur dann
 * eingesetzt, wenn das Ziel fehlt - liegt dort inzwischen eine Datei (Sony hat den Gesamtzähler selbst angelegt), wird nichts angefasst und
 * alles schon Eingesetzte wieder entfernt (nur eigene Dateien). */
#ifdef KERN_LOESCHEN
/* eine Datei ohne Überschreiben einsetzen: direkt das Ziel mit O_CREAT|O_EXCL|O_NOFOLLOW anlegen; 0 = eingesetzt.
 * NEU 1.9 (Prüfung 701 P3-4/P2-2): kein temp+lstat+rename mehr - O_EXCL schlägt fehl, wenn das Ziel schon da ist (nie überschreiben),
 * ohne Zeitfenster; O_NOFOLLOW folgt keiner Verknüpfung. Besitzer/Rechte vom Ordner (ost) werden gesetzt. */
static int p4_einsetzen(const char *ordner, const char *name, const void *inhalt, size_t n, mode_t modus, const struct stat *ost)
{
    char z[200];
    snprintf(z, sizeof z, "%s/%s", ordner, name);
    int fd = open(z, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd < 0) return -1;   /* EEXIST = schon da -> nie überschreiben */
    bool ok = write(fd, inhalt, n) == (ssize_t)n && fsync(fd) == 0;
    if (close(fd) != 0) ok = false;
    if (!ok || chown(z, ost->st_uid, ost->st_gid) != 0 || chmod(z, modus) != 0) { unlink(z); return -1; }
    return 0;
}
/* NEU 1.9 (da_Chris86 22.12.2026, .102): löscht man den Gesamtzähler, legt die PS5 nach Sekunden selbst einen neuen an - ohne Zusammenfassung
 * und ohne ein einziges PS4-Spiel in der Liste (Befund 15.12.2026, Fall D). Den hielt das Zurückholen für "da" und wollte nur eintragen -
 * das scheitert an der leeren Liste. 1 = da, aber leer (darf ersetzt werden), 0 = keiner da bzw. mit Spielen, -1 = unklar (nie ersetzen) */
/* Prüfung 728 (P3): ein abgebrochenes Ersetzen des leeren Gesamtzählers zurücknehmen. Merker P4_ARBEIT/ersetzt_<Konto> = welche Dateien der
 * PS5 vorher da waren (Bits wie n3). Mit Merker: beiseite Gelegtes zurück, eigene halb eingesetzte Dateien weg, noch nicht Bewegtes bleibt.
 * Ohne Merker war das Ersetzen fertig (der Merker geht zuerst weg) - dann nur übrig gebliebene .ps5c_leer weg. */
static bool p4_leer_aufraeumen(const char *konto)   /* Prüfung 729 P2-1: false = Reste stehen gelassen - dann nichts ersetzen */
{
    static const char *const n3[3] = { "trpsummary.dat", "sealedkey", "trophy.img" };
    char liste[120], m[200], p[3][200], z2[3][220]; struct stat st, ms;
    snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto); snprintf(m, sizeof m, P4_ARBEIT "/ersetzt_%s", konto);
    int maske = -1;
    { int fd = open(m, O_RDONLY | O_NOFOLLOW); if (fd >= 0) { char b[8] = ""; if (fstat(fd, &ms) == 0 && read(fd, b, sizeof b - 1) > 0) maske = atoi(b) & 7; close(fd); } }
    bool alles = true, alt[3], da[3], fremd = false;
    for (int i = 0; i < 3; i++) {
        snprintf(p[i], sizeof p[i], "%s/%s", liste, n3[i]); snprintf(z2[i], sizeof z2[i], "%s.ps5c_leer", p[i]);
        alt[i] = lstat(z2[i], &st) == 0;
        da[i] = lstat(p[i], &st) == 0;
        /* Prüfung 729 P2-1: eigen ist nur eine gewöhnliche Datei, angelegt und zuletzt geändert in den 30 Sekunden nach dem Merker */
        if (maske >= 0 && da[i] && (alt[i] || !(maske & (1 << i))))
            if (!(S_ISREG(st.st_mode) && st.st_ctime >= ms.st_mtime - 2 && st.st_ctime <= ms.st_mtime + 30 && st.st_mtime <= ms.st_mtime + 30)) fremd = true;
    }
    if (maske < 0) {   /* ohne Merker war das Ersetzen fertig - nur ein übrig gebliebenes .ps5c_leer weg (zurück, wenn am Platz nichts liegt) */
        for (int i = 0; i < 3; i++) {
            if (!alt[i]) continue;
            if (da[i]) unlink(z2[i]);
            else if (rename(z2[i], p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be put back" : "PS4-Trophäen: %s ließ sich nicht zurücklegen", z2[i]); }
        }
        return alles;
    }
    if (fremd) {   /* Prüfung 730 P2-1/P3-2: für den Gesamtzähler als Ganzes entscheiden - liegt am Platz auch nur eine Datei, die die PS5 nach dem
                    * Abbruch angelegt oder weitergeführt hat, bleibt der Platz ganz unangetastet (nie Schlüssel und Abbild mischen). Beiseite liegt
                    * dann nur der vorher geprüft leere alte Gesamtzähler - der kommt weg, sonst bliebe das Zurückholen für dieses Konto gesperrt */
        for (int i = 0; i < 3; i++) if (alt[i] && unlink(z2[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be removed" : "PS4-Trophäen: %s ließ sich nicht entfernen", z2[i]); }
        if (alles) unlink(m);
        if (alles) sony_log(SP_EN ? "PS4 trophies: after an interrupted replacement the PS5 has created its own trophy totals (%s) - they stay as they are, the leftovers were cleaned up"
                                  : "PS4-Trophäen: nach einem abgebrochenen Ersetzen hat die PS5 selbst einen Gesamtzähler (%s) angelegt - der bleibt, die Reste wurden aufgeräumt", konto);   /* Prüfung 731 P3-3: nur, wenn es stimmt */
        return alles;
    }
    for (int i = 0; i < 3; i++) {   /* alles am Platz stammt vom abgebrochenen Ersetzen (oder ist das noch nicht bewegte Original): zurücknehmen */
        if (!alt[i]) {
            if (da[i] && !(maske & (1 << i)) && unlink(p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be removed" : "PS4-Trophäen: %s ließ sich nicht entfernen", p[i]); }
            continue;
        }
        if (da[i] && unlink(p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be removed" : "PS4-Trophäen: %s ließ sich nicht entfernen", p[i]); continue; }
        if (rename(z2[i], p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be put back" : "PS4-Trophäen: %s ließ sich nicht zurücklegen", z2[i]); }
    }
    if (alles) { unlink(m); sony_log(SP_EN ? "PS4 trophies: an interrupted replacement of the trophy totals (%s) was undone" : "PS4-Trophäen: abgebrochenes Ersetzen des Gesamtzählers (%s) zurückgenommen", konto); }
    else sony_log(SP_EN ? "PS4 trophies: an interrupted replacement of the trophy totals (%s) could not be fully undone - the leftovers stay, nothing is replaced; please send the log"
                        : "PS4-Trophäen: abgebrochenes Ersetzen des Gesamtzählers (%s) nicht ganz zurückgenommen - die Reste bleiben, es wird nichts ersetzt; bitte das Protokoll schicken", konto);
    return alles;
}
static int p4_leer_innen(const char *konto)
{
    if (!p4_leer_aufraeumen(konto)) return -1;   /* Prüfung 729 P2-1 */
    char liste[120], p[200], grund[300] = ""; struct stat st;
    snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto);
    snprintf(p, sizeof p, "%s/trophy.img", liste);
    if (lstat(p, &st) != 0) return errno == ENOENT ? 0 : -1;
    snprintf(p, sizeof p, "%s/trpsummary.dat", liste);
    if (lstat(p, &st) == 0) {   /* eine Zusammenfassung schreibt die PS5 nur zu einer Liste mit Spielen - leer nur, wenn sie 0 zählt */
        size_t sn = 0; unsigned char *sd = p4_lies(p, 4096, &sn); int sw[4] = { 0, 0, 0, 0 };
        int sok = sd ? kern_trpsummary_werte(sd, sn, sw) : -1; free(sd);
        if (sok != 1 || sw[0] || sw[1] || sw[2] || sw[3]) return sok == 1 ? 0 : -1;
    }
    if (!p4_einhaengen(liste, "liste", grund, sizeof grund)) { sony_log(SP_EN ? "PS4 trophies: empty check of the trophy totals (%s): %s" : "PS4-Trophäen: Prüfung auf leeren Gesamtzähler (%s): %s", konto, grund); return -1; }
    int r;
    if (stat(P4_MP "/TRPUSER.DAT", &st) != 0) r = errno == ENOENT ? 1 : -1;
    else if (st.st_size == 0) r = 1;
    else { size_t n = 0; unsigned char *d = p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n); int c = d ? kern_trpuser_anzahl(d, n) : -1; free(d); r = c < 0 ? -1 : c == 0 ? 1 : 0; }
    if (!p4_aushaengen()) r = -1;
    return r;
}
static antwort p4_zaehler_innen(arena *a, const char *konto, const char *quelle, const char *const *beh, int bn)
{
    char grund[300] = "", liste[120]; snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto);
    char p[200]; struct stat ost;
    if (stat(liste, &ost) != 0 || !S_ISDIR(ost.st_mode)) return sony_antwort(a, 550, SA("550 Ordner des Gesamtzählers fehlt - nichts geändert", "550 folder of the trophy totals is missing - nothing changed"));
    static const char *const n3[3] = { "trpsummary.dat", "sealedkey", "trophy.img" };
    bool leer_weg = false;   /* 22.12.2026: ein leerer (von der PS5 angelegter) wird ersetzt - nie einer mit Spielen */
    struct stat leer_st; memset(&leer_st, 0, sizeof leer_st);
    if (!p4_leer_aufraeumen(konto))   /* Prüfung 727/728 P3: Reste eines abgebrochenen Ersetzens; 729 P2-1: stehen gelassene Reste - nichts ersetzen */
        return sony_antwort(a, 550, SA("550 Reste eines abgebrochenen Einsetzens des Gesamtzählers liegen noch da - nichts geändert, bitte das Protokoll schicken", "550 leftovers of an interrupted replacement of the trophy totals are still there - nothing changed, please send the log"));
    { bool irgend = false, bild = false; for (int i = 0; i < 3; i++) { struct stat st; snprintf(p, sizeof p, "%s/%s", liste, n3[i]); if (lstat(p, &st) == 0) { irgend = true; if (i == 2) { bild = true; leer_st = st; } } }
      if (irgend) {
          int l = bild ? p4_leer_innen(konto) : -1;   /* Prüfung 727 P3-3: ohne trophy.img oder nicht prüfbar - nie "mit Spielen" behaupten */
          if (l == 0) return sony_antwort(a, 550, SA("550 dort liegt inzwischen ein Gesamtzähler mit PS4-Spielen - nichts geändert", "550 there are trophy totals with PS4 games now - nothing changed"));
          if (l != 1) return sony_antwort(a, 550, SA("550 dort liegt ein Gesamtzähler, der sich nicht prüfen ließ - nichts geändert", "550 there are trophy totals that could not be checked - nothing changed"));
          leer_weg = true;
      } }
    for (int i = 0; i < 3 && !leer_weg; i++) { struct stat st; snprintf(p, sizeof p, "%s/%s", liste, n3[i]); if (lstat(p, &st) == 0) return sony_antwort(a, 550, SA("550 dort liegt inzwischen ein Gesamtzähler - nichts geändert", "550 there is a trophy totals file there now - nothing changed")); }
    snprintf(p, sizeof p, "%s/trpsummary.dat", quelle);
    size_t sn = 0; unsigned char *sd = p4_lies(p, 4096, &sn);
    int sw[4] = { 0, 0, 0, 0 };
    int sok = sd ? kern_trpsummary_werte(sd, sn, sw) : -1;
    free(sd);
    snprintf(p, sizeof p, "%s/sealedkey", quelle);
    size_t kn = 0; unsigned char *kd = p4_lies(p, 4096, &kn);
    if (!kd || kn == 0) { free(kd); return sony_antwort(a, 550, SA("550 Schlüssel des Gesamtzählers in der Sicherung nicht lesbar - nichts geändert", "550 key of the trophy totals in the backup not readable - nothing changed")); }
    /* 1. Kopie einhängen, kürzen, nachlesen */
    if (!p4_einhaengen(quelle, "liste", grund, sizeof grund)) { free(kd); return sony_antwort(a, 550, a_fmt(a, "550 %s", grund)); }
    size_t n = 0; unsigned char *d = p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n);
    int alt[4] = { 0, 0, 0, 0 }, neu4[4] = { 0, 0, 0, 0 }; size_t neu = n; const char *g = NULL; int fehlen = 0;
    int r = d ? kern_trpuser_nur(d, n, beh, bn, neu4, alt, &neu, &g, &fehlen) : -1;
    if (!d) g = SA("Liste der PS4-Spiele in der Sicherung nicht lesbar", "list of PS4 games in the backup not readable");
    if (r >= 0 && sok == 1 && memcmp(alt, sw, sizeof alt) != 0) { r = -1; g = SA("Liste und Zusammenfassung der PS4-Trophäen in der Sicherung zählen verschieden", "list and summary of the PS4 trophies in the backup count differently"); }
    if (r >= 0 && sok != 1 && memcmp(alt, neu4, sizeof alt) != 0) { r = -1; g = SA("Zusammenfassung der PS4-Trophäen (trpsummary.dat) in der Sicherung nicht lesbar", "summary of the PS4 trophies (trpsummary.dat) in the backup not readable"); }
    if (r >= 0 && fehlen > 0) { r = -1; g = SA("nicht alle zurückgeholten PS4-Spiele stehen in dieser Sicherung des Gesamtzählers - er würde ihre Trophäen nicht zählen; nichts geändert", "not all restored PS4 games are in this backup of the trophy totals - it would not count their trophies; nothing changed"); }   /* P2-1 (Prüfung 702): keinen unvollständigen Gesamtzähler einsetzen */
    bool ok = r >= 0;
    if (ok && r > 0) {
        int fd = open(P4_MP "/TRPUSER.DAT", O_WRONLY | O_TRUNC);
        ok = fd >= 0 && write(fd, d, neu) == (ssize_t)neu && fsync(fd) == 0;
        if (fd >= 0 && close(fd) != 0) ok = false;
        size_t n2 = 0; unsigned char *d2 = ok ? p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n2) : NULL;
        ok = ok && d2 && n2 == neu && memcmp(d2, d, neu) == 0;
        free(d2);
        if (!ok) g = SA("gekürzte Liste ließ sich nicht sicher schreiben", "the shortened list could not be written safely");
    }
    free(d);
    if (!p4_aushaengen()) { ok = false; g = SA("Liste der PS4-Spiele ließ sich nicht wieder schließen", "list of PS4 games could not be closed again"); }
    if (!ok) { free(kd); return sony_antwort(a, 550, a_fmt(a, SA("550 %s - nichts geändert", "550 %s - nothing changed"), g ? g : "")); }
    /* 2. einsetzen: Zusammenfassung, Schlüssel, zuletzt das Abbild - ohne Überschreiben, bei einem Fehler die eigenen wieder weg */
    size_t ln = 0; unsigned char *ld = p4_lies(P4_ARBEIT "/liste.img", 64u << 20, &ln);
    char txt[200]; int tl = sok == 1 ? kern_trpsummary_text(neu4, txt, sizeof txt) : -1;
    int gesetzt = 0, beiseite = 0;
    bool e_ok = ld && ln > 0 && (sok != 1 || tl > 0);
    if (e_ok && leer_weg) {   /* Prüfung 727 P3-4: direkt davor noch einmal - nicht geöffnet und trophy.img unverändert seit der Prüfung */
        struct stat jetzt; snprintf(p, sizeof p, "%s/trophy.img", liste);
        if (p4_belegt(konto) != 0 || lstat(p, &jetzt) != 0 || jetzt.st_ino != leer_st.st_ino || jetzt.st_size != leer_st.st_size || jetzt.st_mtime != leer_st.st_mtime) {
            free(ld); free(kd);
            return sony_antwort(a, 550, SA("550 der Gesamtzähler der PS5 hat sich gerade verändert oder ist geöffnet - nichts geändert", "550 the PS5's trophy totals just changed or are open - nothing changed"));
        }
    }
    char merker[200]; snprintf(merker, sizeof merker, P4_ARBEIT "/ersetzt_%s", konto);
    if (e_ok && leer_weg) {   /* Prüfung 728 (P3): erst den Merker (welche Dateien der PS5 da sind), dann beiseite legen */
        int maske = 0; for (int i = 0; i < 3; i++) { struct stat st; snprintf(p, sizeof p, "%s/%s", liste, n3[i]); if (lstat(p, &st) == 0) maske |= 1 << i; }
        mkdir(P4_ARBEIT, 0777);
        int fd = open(merker, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600); char b[4]; int bl = snprintf(b, sizeof b, "%d", maske);
        e_ok = fd >= 0 && write(fd, b, (size_t)bl) == bl && fsync(fd) == 0;
        if (fd >= 0 && close(fd) != 0) e_ok = false;
        if (!e_ok) unlink(merker);
    }
    if (e_ok && leer_weg) {   /* 22.12.2026: den leeren beiseite legen (.ps5c_leer) - geht etwas schief, kommt er unverändert zurück */
        for (int i = 0; i < 3 && e_ok; i++) {
            char z2[220]; struct stat st; snprintf(p, sizeof p, "%s/%s", liste, n3[i]); snprintf(z2, sizeof z2, "%s.ps5c_leer", p);
            if (lstat(p, &st) != 0) continue;
            unlink(z2);
            if (rename(p, z2) == 0) beiseite |= 1 << i; else e_ok = false;
        }
    }
    if (e_ok && sok == 1) { e_ok = p4_einsetzen(liste, "trpsummary.dat", txt, (size_t)tl, 0770, &ost) == 0; if (e_ok) gesetzt = 1; }
    if (e_ok) { e_ok = p4_einsetzen(liste, "sealedkey", kd, kn, 0770, &ost) == 0; if (e_ok) gesetzt |= 2; }
    if (e_ok) { e_ok = p4_einsetzen(liste, "trophy.img", ld, ln, 0700, &ost) == 0; if (e_ok) gesetzt |= 4; }
    free(ld); free(kd);
    if (!e_ok) {
        for (int i = 0; i < 3; i++) if (gesetzt & (1 << i)) { snprintf(p, sizeof p, "%s/%s", liste, n3[i]); unlink(p); }
        bool zurueck_ok = true;   /* Prüfung 728 (P3): alle versuchen, nicht beim ersten Fehler aufhören */
        for (int i = 0; i < 3; i++) if (beiseite & (1 << i)) { char z2[220]; snprintf(p, sizeof p, "%s/%s", liste, n3[i]); snprintf(z2, sizeof z2, "%s.ps5c_leer", p);
            if (rename(z2, p) != 0) { zurueck_ok = false; sony_log(SP_EN ? "PS4 trophies: %s could not be put back" : "PS4-Trophäen: %s ließ sich nicht zurücklegen", z2); } }
        if (leer_weg && zurueck_ok) unlink(merker);   /* sonst bleibt der Merker - das nächste Zurückholen nimmt den Rest zurück */
        if (!zurueck_ok) return sony_antwort(a, 550, SA("550 Gesamtzähler ließ sich nicht einsetzen, der leere der PS5 nicht ganz zurücklegen - bitte das Protokoll schicken", "550 trophy totals could not be put in place, the PS5's empty ones not fully put back - please send the log"));
        return sony_antwort(a, 550, SA("550 Gesamtzähler ließ sich nicht einsetzen - nichts geändert", "550 the trophy totals could not be put in place - nothing changed"));
    }
    if (leer_weg) {   /* Prüfung 728: erst der Merker - danach gilt das Ersetzen als fertig; 730 (Ablauf B): das Löschen gleich festschreiben */
        unlink(merker); int dfd = open(P4_ARBEIT, O_RDONLY | O_DIRECTORY); if (dfd >= 0) { fsync(dfd); close(dfd); }
    }
    for (int i = 0; i < 3; i++) if (beiseite & (1 << i)) { char z2[220]; snprintf(z2, sizeof z2, "%s/%s.ps5c_leer", liste, n3[i]); unlink(z2); }
    if (leer_weg) sony_log(SP_EN ? "PS4 trophies: the empty trophy totals the PS5 had created itself (%s) were replaced" : "PS4-Trophäen: den leeren Gesamtzähler, den die PS5 selbst angelegt hatte (%s), ersetzt", konto);
    sony_log(SP_EN ? "PS4 trophies: trophy totals (%s) restored from the backup with the restored games, %d not restored removed from the list"
                   : "PS4-Trophäen: Gesamtzähler (%s) aus der Sicherung eingesetzt, mit den zurückgeholten Spielen - %d nicht zurückgeholte aus der Liste gestrichen", konto, r);
    return sony_antwort(a, 200, a_fmt(a, "200 %d %d", r, fehlen));   /* P2-1 */
}
#endif
static antwort ps4tr_frei(arena *a, const char *konto)   /* NEU 1.9 (Prüfung 699 P1) */
{
    if (!konto || strlen(konto) != 8 || strspn(konto, "0123456789abcdef") != 8) return sony_antwort(a, 550, "550 no");
    int b = p4_belegt(konto);
    if (b > 0) return sony_antwort_art(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"), ANTW_SPIEL_OFFEN);   /* Prüfung 765 P3-4 */
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert", "550 whether the trophies are open could not be checked - nothing changed"));
    return sony_antwort(a, 200, "200 frei");
}
static antwort ps4tr_leer(arena *a, const char *konto)   /* NEU 1.9 (22.12.2026) */
{
    if (!konto || strlen(konto) != 8 || strspn(konto, "0123456789abcdef") != 8) return sony_antwort(a, 550, "550 no");
    if (!p4_bereit()) return sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"));
    if (p4_belegt(konto) != 0) return sony_antwort(a, 550, SA("550 die Trophäen sind gerade geöffnet bzw. unklar", "550 the trophies are open right now or unclear"));
#ifdef KERN_LOESCHEN
    p4_rechte alt; p4_rechte_holen(&alt);
    int r = p4_leer_innen(konto);
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    if (r < 0) return sony_antwort(a, 550, SA("550 ob der Gesamtzähler leer ist, ließ sich nicht prüfen", "550 whether the trophy totals are empty could not be checked"));
    return sony_antwort(a, 200, r == 1 ? "200 1" : "200 0");
#else
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
static antwort ps4tr_zaehler(arena *a, const char *konto, const char *quelle, const char *csv)
{
    if (!konto || strlen(konto) != 8 || strspn(konto, "0123456789abcdef") != 8 || !csv || !csv[0] || !quelle || !zugriff_sicherung_ablage_ok(quelle)) return sony_antwort(a, 550, "550 no");
    if (!p4_bereit()) return sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"));
    int platz = 1; for (const char *c = csv; *c; c++) if (*c == ',') platz++;   /* Prüfung 699 P2-4: keine feste Grenze */
    const char **beh = a_hole(a, sizeof(char *) * (size_t)platz); int bn = 0;
    char *k = a_kopie(a, csv);
    for (char *t = strtok(k, ","); t && bn < platz; t = strtok(NULL, ",")) { if (strlen(t) != 12 || strncmp(t, "NPWR", 4)) return sony_antwort(a, 550, "550 no"); beh[bn++] = t; }
    if (bn == 0) return sony_antwort(a, 550, "550 no");
    int b = p4_belegt(konto);
    if (b > 0) return sony_antwort(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"));
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert", "550 whether the trophies are open could not be checked - nothing changed"));
#ifdef KERN_LOESCHEN
    p4_rechte alt; p4_rechte_holen(&alt);
    antwort r = p4_zaehler_innen(a, konto, quelle, beh, bn);
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    return r;
#else
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
/* NEU 1.9: PKG-App aus der Sicherung über Sonys Installer neu installieren. Steht die App schon im Menü, passiert nichts ("200 0").
 * Sonys Installer kopiert im Hintergrund weiter; ob er fertig ist, prüft der Ablauf selbst (EINGETRAGEN?, Größe von app.pkg). */
static antwort pkg_installieren(arena *a, const char *pkg, const char *id)
{
#ifdef KERN_LOESCHEN
    struct stat st;
    if (stat(pkg, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) return sony_antwort(a, 550, SA("550 gesicherte App-Datei nicht gefunden", "550 saved app file not found"));
    int e = 0;
    int r = sony_bereit(&e);
    if (r != 1) return sony_antwort(a, 550, a_fmt(a, SA("550 Sonys Installer antwortet nicht (0x%08X)", "550 Sony's installer does not answer (0x%08X)"), (unsigned)e));
    int ein = sony_eingetragen(id);
    if (ein == 1) return sony_antwort(a, 200, SA("200 0 - die App ist schon installiert", "200 0 - the app is already installed"));
    if (ein < 0) return sony_antwort(a, 550, SA("550 ob die App installiert ist, ließ sich nicht prüfen - nichts geändert", "550 whether the app is installed could not be checked - nothing changed"));
    if (strlen(pkg) >= sizeof ((sony_auftrag *)0)->uri) return sony_antwort(a, 550, SA("550 Pfad zu lang", "550 path too long"));
    if (!sony_rufe2(5, id, pkg, 60000, &e, NULL)) return sony_antwort(a, 550, SA("550 Sonys Installer antwortet nicht - die PS5 bitte neu starten", "550 Sony's installer does not answer - please restart the PS5"));
    if (e != 0) {
        sony_log(SP_EN ? "Install %s from %s: Sony's installer declined (0x%08X, own id 0x%016llx, during 0x%016llx)" : "Installation %s aus %s: Sonys Installer lehnt ab (0x%08X, eigene Kennung 0x%016llx, währenddessen 0x%016llx)",
                 id, pkg, (unsigned)e, (unsigned long long)sony_kennung_alt, (unsigned long long)sony_kennung_beim);
        return sony_antwort(a, 550, a_fmt(a, SA("550 Sonys Installer lehnt ab (0x%08X)", "550 Sony's installer declined (0x%08X)"), (unsigned)e));
    }
    sony_log(SP_EN ? "Install %s from %s: started" : "Installation %s aus %s: gestartet", id, pkg);
    return sony_antwort(a, 200, SA("200 1 Installation läuft", "200 1 installation running"));
#else
    (void)pkg; (void)id;
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
/* NEU 1.9 (da_Chris86 20.12.2026): eine zurückgeholte Tool-Kachel bei Sony eintragen - wie die eigene Kachel (start/kachel.c) über
 * AppInstallAll; das trägt alle Ordner in /user/app ohne Kachel ein, so wie es die Tools selbst bei ihrem Start tun */
static antwort kachel_eintragen(arena *a, const char *id)
{
#ifdef KERN_LOESCHEN
    int e = 0;
    if (sony_bereit(&e) != 1) return sony_antwort(a, 550, a_fmt(a, SA("550 Sonys Installationsdienst antwortet nicht (0x%08X)", "550 Sony's installation service does not answer (0x%08X)"), (unsigned)e));
    int ein = sony_eingetragen(id);
    if (ein == 1) return sony_antwort(a, 200, SA("200 0 - die Kachel ist schon da", "200 0 - the tile is already there"));
    if (ein < 0) return sony_antwort(a, 550, SA("550 ob die Kachel da ist, ließ sich nicht prüfen - nichts geändert", "550 whether the tile exists could not be checked - nothing changed"));
    /* Prüfung 712 P2-1: gibt es den Einzel-Eintrag nicht, trägt Sony mit dem Sammel-Eintrag jeden Ordner in /user/app ohne Kachel ein -
     * vorher merken, welche das sind, und danach ins Protokoll schreiben, welche Sony mit eingetragen hat (wie start/kachel.c) */
    static char vorher[64][16]; int vn = 0;
    { DIR *d = opendir("/user/app"); struct dirent *de;
      while (d && vn < 64 && (de = readdir(d)) != NULL) if (strlen(de->d_name) == 9 && strcmp(de->d_name, id) && sony_eingetragen(de->d_name) == 0) snprintf(vorher[vn++], 16, "%s", de->d_name);
      if (d) closedir(d); }
    int einzeln = 0;
    if (!sony_rufe(6, id, 30000, &e, &einzeln)) return sony_antwort(a, 550, SA("550 Sonys Installationsdienst antwortet nicht", "550 Sony's installation service does not answer"));
    if (!einzeln) {
        char mit[700]; size_t ml = 0; mit[0] = 0;
        for (int i = 0; i < vn; i++) if (sony_eingetragen(vorher[i]) == 1 && ml + 12 < sizeof mit) ml += (size_t)snprintf(mit + ml, sizeof mit - ml, "%s%s", ml ? ", " : "", vorher[i]);
        sony_log(SP_EN ? "Tile %s: Sony's collective entry (no single entry on this firmware) - also added by Sony: %s" : "Kachel %s: Sonys Sammel-Eintrag (Einzel-Eintrag gibt es auf dieser Firmware nicht) - von Sony mit eingetragen: %s", id, mit[0] ? mit : (SP_EN ? "none" : "keine"));
    }
    if (e != 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Sony trägt die Kachel nicht ein (0x%08X)", "550 Sony does not add the tile (0x%08X)"), (unsigned)e));
    for (int i = 0; i < 20; i++) {
        if (sony_eingetragen(id) == 1) { sony_log(SP_EN ? "Tile %s: added again" : "Kachel %s: wieder eingetragen", id); return sony_antwort(a, 200, SA("200 1 Kachel eingetragen", "200 1 tile added")); }
        sony_warte(500);
    }
    sony_log(SP_EN ? "Tile %s: Sony accepted the request, but the tile is not listed after 10 s" : "Kachel %s: Sony hat den Auftrag angenommen, führt die Kachel nach 10 s aber nicht", id);
    return sony_antwort(a, 550, SA("550 Sony hat die Kachel nicht übernommen", "550 Sony did not take over the tile"));
#else
    (void)id;
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
/* NEU 1.9 (Sichern und Wiederherstellen): Kennung der Konsole für den Ordner der Sicherung - aus Sonys OpenPsId, aber nur als
 * Prüfsumme (die Kennung selbst steht so nie auf dem Laufwerk). NULL = nicht lesbar (dann heißt der Ordner "PS5"). */
int sceKernelGetOpenPsId(void *id);
static const char *konsole_kennung(arena *a)
{
    unsigned char id[16], h[32];
    if (sceKernelGetOpenPsId(id) != 0) return NULL;
    kern_sha256(id, sizeof id, h);
    return a_fmt(a, "PS5-%02x%02x%02x%02x%02x%02x", h[0], h[1], h[2], h[3], h[4], h[5]);
}
static antwort ps4tr_eintrag(arena *a, const char *ordner, const char *hex)
{
    char konto[9], npwr[13];
    if (!ordner || !zugriff_ps4tr_pfad(ordner, konto, npwr)) return sony_antwort(a, 550, SA("550 kein Trophäen-Fortschritt eines PS4-Spiels", "550 not the trophy progress of a PS4 game"));
    if (!p4_bereit()) return sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"));
    char p[160]; struct stat st;
    snprintf(p, sizeof p, "/user/home/%s/trophy/data/sce_trop/trophy.img", konto);
    if (stat(p, &st) != 0) return hex ? sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele fehlt - erst den Trophäen-Gesamtzähler zurückholen", "550 the list of PS4 games is missing - restore the trophy totals first"))
                                      : sony_antwort(a, 200, "200 -");
    if (hex) {
        snprintf(p, sizeof p, "%s/trophy.img", ordner);
        if (stat(p, &st) != 0) return sony_antwort(a, 550, SA("550 Fortschritt des Spiels nicht gefunden - erst zurückholen", "550 the game's progress was not found - restore it first"));
    }
    int b = p4_belegt(konto);
    if (b > 0) return sony_antwort(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"));
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert", "550 whether the trophies are open could not be checked - nothing changed"));
#ifdef KERN_LOESCHEN
    unsigned char e[0x110];
    if (hex) {
        if (strlen(hex) != 2 * sizeof e) return sony_antwort(a, 550, SA("550 gesicherter Eintrag hat einen unbekannten Aufbau", "550 saved entry has an unknown layout"));
        for (size_t i = 0; i < sizeof e; i++) {
            int h = p4_hexwert(hex[2 * i]), l = p4_hexwert(hex[2 * i + 1]);
            if (h < 0 || l < 0) return sony_antwort(a, 550, SA("550 gesicherter Eintrag hat einen unbekannten Aufbau", "550 saved entry has an unknown layout"));
            e[i] = (unsigned char)(h << 4 | l);
        }
    }
    p4_rechte alt; p4_rechte_holen(&alt);
    antwort r = hex ? p4_eintragen_innen(a, ordner, konto, npwr, e) : p4_eintrag_holen(a, konto, npwr);
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    return r;
#else
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}

/* NEU 1.0.7: Benachrichtigung oben rechts (Aufbau wie start/ps5cleanup.c melde(), nach ShadowMountPlus sm_platform.h) */
typedef struct { char unused[45]; char message[3075]; } pl_meldung_t;
int sceKernelSendNotificationRequest(int, pl_meldung_t *, size_t, int);
void plattform_melden(const char *text)
{
    pl_meldung_t m; memset(&m, 0, sizeof m);
    snprintf(m.message, sizeof m.message, "%s", text ? text : "");
    int e = sceKernelSendNotificationRequest(0, &m, sizeof m, 0);
    klog_printf("PS5 Cleanup: Benachrichtigung -> %d: %s\n", e, m.message);
}

/* NEU 1.0.6: Diagnoseprotokoll der Selbstentfernung = Kernel-Protokoll (liegt außerhalb der zu löschenden Daten) */
/* ------------------------------------------------------------- 1.0.6 Fix: Absturzmelder (pl_meldung_t s. o., 1.0.7) */
static const char *am_name = "PS5 Cleanup";
static volatile sig_atomic_t am_schon = 0;
/* F-042 (29.12.2026, .44: "Speicherzugriffsfehler, Schritt: Nachschauen" - mehr stand nirgends, die Ursache ließ sich nur durch Nachstellen finden):
 * die Meldung nennt jetzt die Stelle im Programm (Abstand zum Anfang der ELF, wie in ihrer Symbolliste), das Kernel-Protokoll dazu die Stellen
 * darüber. Der Kern legt den Zustand (Register) auf den Stapel des Fadens, darüber liegt der Stapel der abgestürzten Funktion: gesucht wird
 * dort nach Adressen aus unserem Programmteil - so hängt nichts vom Aufbau ab, den Sony dem Zustand gibt. Nur lesen. */
extern char __image_start[] __attribute__((visibility("hidden"))), __text_start[] __attribute__((visibility("hidden"))), __text_end[] __attribute__((visibility("hidden")));
#define AM_ZUSTAND 0x400   /* so viel liegt sicher auf dem Stapel (Zustand vom Kern) */
static const uintptr_t *am_zustand; static const void *am_adresse;   /* vom Signal; NULL = ohne (kein Arbeitsspeicher mehr) */
static unsigned long am_stelle(uintptr_t w) { return w > (uintptr_t)__text_start && w < (uintptr_t)__text_end ? (unsigned long)(w - (uintptr_t)__image_start) : 0; }
static void am_melden(const char *grund)
{
    if (am_schon) _exit(1);
    am_schon = 1;
    static pl_meldung_t m;
    memset(&m, 0, sizeof m);
    static char wo[48]; wo[0] = 0;
    /* Prüfung 776 P3-6: zuerst dort, wo der Kern die Absturzadresse ablegt (Sony 0xE0, FreeBSD 0xB0) - ein Register davor kann einen Funktionszeiger halten */
    static const unsigned char AM_WO[2] = { 0xE0 / 8, 0xB0 / 8 };
    for (size_t i = 0; am_zustand && i < 2 + AM_ZUSTAND / sizeof *am_zustand; i++) {
        unsigned long s = am_stelle(am_zustand[i < 2 ? AM_WO[i] : i - 2]);
        if (s) { snprintf(wo, sizeof wo, i == 0 ? SP_EN ? ", place %lx" : ", Stelle %lx" : SP_EN ? ", place near %lx" : ", Stelle etwa %lx", s); break; }   /* Prüfung 777 P3-4: außerhalb des eigenen Programms abgestürzt - ungefähr */
    }
    snprintf(m.message, sizeof m.message, SP_EN
             ? "%s crashed: %s. Step: %s%s%s. Memory %.0f MB (peak %.0f MB). Please send a photo of this message to the developer (GitHub: PS5-Cleanup)."
             : "%s ist abgestürzt: %s. Schritt: %s%s%s. Speicher %.0f MB (Höchststand %.0f MB). Bitte ein Foto dieser Meldung an den Entwickler schicken (GitHub: PS5-Cleanup).",
             am_name, grund, basis_schritt ? basis_schritt : "?", basis_zaehlt ? (SP_EN ? ", sizes being counted" : ", Größen werden gezählt") : "", wo,
             basis_speicher_belegt() / 1048576.0, basis_speicher_spitze() / 1048576.0);
    klog_printf("PS5 Cleanup: ABSTURZ - %s\n", m.message);
    sceKernelSendNotificationRequest(0, &m, sizeof m, 0);
    if (am_zustand) {   /* erst nach der Meldung: am Ende des Stapels kann das Lesen selbst abstürzen - dann endet der Prozess eben hier */
        klog_printf("PS5 Cleanup: ABSTURZ - Adresse %p, Stellen im Programm (neueste zuerst):\n", am_adresse);
        unsigned long alt = 0;
        for (int i = 0, n = 0; i < 1500 && n < 40; i++) { unsigned long s = am_stelle(am_zustand[i]); if (s && s != alt) { klog_printf("PS5 Cleanup: ABSTURZ - %lx\n", s); alt = s; n++; } }
    }
    _exit(1);
}
static void am_signal(int sig, siginfo_t *si, void *zustand)
{
    if (!am_schon) { am_adresse = si ? si->si_addr : NULL; am_zustand = ((uintptr_t)zustand & 7) == 0 ? zustand : NULL; }
    const char *g = sig == SIGSEGV ? (SP_EN ? "memory access error (SIGSEGV)" : "Speicherzugriffsfehler (SIGSEGV)")
                  : sig == SIGBUS ? (SP_EN ? "bus error (SIGBUS)" : "Busfehler (SIGBUS)")
                  : sig == SIGILL ? (SP_EN ? "illegal instruction (SIGILL)" : "ungültiger Befehl (SIGILL)")
                  : sig == SIGFPE ? (SP_EN ? "arithmetic error (SIGFPE)" : "Rechenfehler (SIGFPE)")
                  : basis_grund ? basis_grund : (SP_EN ? "aborted (SIGABRT)" : "abgebrochen (SIGABRT)");
    if (sig == SIGABRT && basis_grund && SP_EN) g = !strcmp(basis_grund, "kein Arbeitsspeicher mehr") ? "out of memory" : "unhandled error";
    am_melden(g);
}
static void am_kein_speicher(size_t n) { (void)n; am_melden(SP_EN ? "out of memory" : "kein Arbeitsspeicher mehr"); }
void plattform_absturzmelder(const char *name)
{
    am_name = name;
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = am_signal; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL); sigaction(SIGABRT, &sa, NULL);
    basis_kein_speicher = am_kein_speicher;
    klog_printf("PS5 Cleanup: %s - Absturzmelder an\n", name);
}

static void diagnose_klog(const char *t) { klog_zeile(t); }

/* NEU 1.0.7 (Hänger 31.10.2026: Speicher der Konsole voll): Messung - alle 2 s ins Kernel-Protokoll, wie viel Speicher die
 * Konsole frei hat und wie viel PS5 Cleanup selbst belegt. Nur lesen (sysctl). Nur in den Testfassungen. */
extern int sceKernelAvailableFlexibleMemorySize(size_t *) __attribute__((weak));   /* Sony: verfügbarer Speicher */
#ifndef KERN_LOESCHEN   /* 1.0.8: Messung und Abfragen nur in den Testfassungen (die echte Fassung meldete sie als unbenutzt) */
static int sysctl_fehler;            /* errno der letzten fehlgeschlagenen Abfrage */
/* 31.10.2026: Puffer 8 Byte - je nach Kernel sind die Zähler 4 oder 8 Byte groß (4 Byte Puffer bei 8-Byte-Zähler = Fehler) */
static long long sysctl_wert(const char *n)
{
    unsigned long long v = 0; size_t l = sizeof v;
    if (sysctlbyname(n, &v, &l, NULL, 0) != 0) { sysctl_fehler = errno; return -1; }
    if (l == 4) return (long long)(unsigned int)v;
    return (long long)v;
}
static void *speicher_messung(void *x)
{
    (void)x;
    usleep(3000000);                 /* erst nach dem Anheben der Rechte (plattform_konsole) */
    /* einmal: welche Abfragen gehen, mit Fehlercode */
    const char *namen[] = { "vm.stats.vm.v_page_size", "vm.stats.vm.v_page_count", "vm.stats.vm.v_free_count", "vm.stats.vm.v_wire_count",
                            "vm.stats.vm.v_active_count", "vm.stats.vm.v_inactive_count", "hw.pagesize", "hw.physmem", "hw.usermem", NULL };
    for (int i = 0; namen[i]; i++) { sysctl_fehler = 0; long long w = sysctl_wert(namen[i]); klog_printf("PS5 Cleanup Speicherprobe: %s = %lld (Fehler %d)\n", namen[i], w, w < 0 ? sysctl_fehler : 0); }
    /* 31.10.2026 (Probe 2): die Konsole selbst auflisten lassen, welche Speicherwerte es gibt (alle sysctl-Namen durchgehen) */
    {
        int oid[CTL_MAXNAME]; size_t on = 1; oid[0] = 1; int gezeigt = 0, gesamt = 0;
        for (int runde = 0; runde < 20000 && gezeigt < 250; runde++) {
            int q[CTL_MAXNAME + 2]; q[0] = 0; q[1] = 2; memcpy(q + 2, oid, on * sizeof(int));
            int nx[CTL_MAXNAME]; size_t nl = sizeof nx;
            if (sysctl(q, (u_int)(on + 2), nx, &nl, NULL, 0) != 0) break;
            on = nl / sizeof(int); memcpy(oid, nx, nl); gesamt++;
            int qn[CTL_MAXNAME + 2]; qn[0] = 0; qn[1] = 1; memcpy(qn + 2, oid, on * sizeof(int));
            char name[256]; size_t ln = sizeof name - 1;
            if (sysctl(qn, (u_int)(on + 2), name, &ln, NULL, 0) != 0) continue;
            name[ln < sizeof name ? ln : sizeof name - 1] = 0;
            if (!(strstr(name, "mem") || strstr(name, "page") || strstr(name, "free") || strstr(name, "wire") || strstr(name, "swap") || !strncmp(name, "vm.", 3))) continue;
            unsigned char w[64]; size_t lw = sizeof w; long long v = -1;
            int r = sysctl(oid, (u_int)on, w, &lw, NULL, 0);
            if (r == 0 && lw == 4) v = (long long)*(unsigned int *)w; else if (r == 0 && lw == 8) v = *(long long *)w;
            klog_printf("PS5 Cleanup Speicherliste: %s = %lld (Länge %zu, Fehler %d)\n", name, v, r == 0 ? lw : 0, r ? errno : 0);
            gezeigt++;
        }
        klog_printf("PS5 Cleanup Speicherliste: %d Werte durchgesehen, %d gezeigt\n", gesamt, gezeigt);
    }
    {
        size_t fl = 0; int r = sceKernelAvailableFlexibleMemorySize ? sceKernelAvailableFlexibleMemorySize(&fl) : -999;
        klog_printf("PS5 Cleanup Speicherprobe: sceKernelAvailableFlexibleMemorySize -> 0x%08X, %zu Byte (%zu MB)\n", (unsigned)r, fl, fl / 1048576);
    }
    {
        struct vmtotal vt; size_t l = sizeof vt; int mib[2] = { CTL_VM, VM_TOTAL };
        int r = sysctl(mib, 2, &vt, &l, NULL, 0);
        klog_printf("PS5 Cleanup Speicherprobe: vm.vmtotal -> %d (Fehler %d), frei %lld Seiten, real %lld, aktiv real %lld\n", r, r ? errno : 0,
                    r ? -1LL : (long long)vt.t_free, r ? -1LL : (long long)vt.t_rm, r ? -1LL : (long long)vt.t_arm);
    }
    long long ps = sysctl_wert("vm.stats.vm.v_page_size"); if (ps <= 0) ps = sysctl_wert("hw.pagesize"); if (ps <= 0) ps = 16384;
    long long min_frei = -1;
    for (;;) {
        long long fr = sysctl_wert("vm.stats.vm.v_free_count"), wi = sysctl_wert("vm.stats.vm.v_wire_count"),
                  ge = sysctl_wert("vm.stats.vm.v_page_count"), ia = sysctl_wert("vm.stats.vm.v_inactive_count"),
                  ac = sysctl_wert("vm.stats.vm.v_active_count");
        long long mb = 1048576 / ps;
        if (fr >= 0 && (min_frei < 0 || fr < min_frei)) min_frei = fr;
        (void)fr; (void)wi; (void)ge; (void)ia; (void)ac; (void)mb;
        /* 31.10.2026: die vm.stats-Werte gibt es auf der PS5 nicht (Fehler 2) - gemessen wird Sonys eigene Angabe */
        size_t fl = 0; int fr2 = sceKernelAvailableFlexibleMemorySize ? sceKernelAvailableFlexibleMemorySize(&fl) : -999;
        static size_t fl_min = (size_t)-1; if (fr2 == 0 && fl < fl_min) fl_min = fl;
        klog_printf("PS5 Cleanup Speicher: Sony verfügbar %zu MB (tiefster %zu MB, Antwort 0x%08X) | PS5 Cleanup %zu MB (Spitze %zu MB)\n",
                    fl / 1048576, fl_min == (size_t)-1 ? 0 : fl_min / 1048576, (unsigned)fr2, basis_speicher_belegt() / 1048576, basis_speicher_spitze() / 1048576);
        usleep(2000000);
    }
    return NULL;
}
#endif

/* NEU 1.0.7 (Hänger 31.10.2026): Sicherheitsbremse für den Kern (zugriff_speicher_knapp). Höchstens alle 0,5 s neu gemessen.
 * Auslöser: PS5 Cleanup selbst über 150 MB (gemessen: bei 281 MB war die Konsole kurz vorm Einfrieren) oder Sonys freier Speicher
 * unter 100 MB (normal ca. 410 MB). */
static bool speicher_knapp(const char **grund)
{
    static struct timespec letzt; static bool knapp; static char text[200];
    struct timespec j; clock_gettime(CLOCK_MONOTONIC, &j);
    long long ms = (long long)(j.tv_sec - letzt.tv_sec) * 1000 + (j.tv_nsec - letzt.tv_nsec) / 1000000;
    if (letzt.tv_sec && ms < 500) { if (knapp) *grund = text; return knapp; }
    letzt = j; knapp = false;
    size_t eigen = basis_speicher_belegt(), fl = 0;
    bool en = plattform_englisch();
    if (eigen > (size_t)150 * 1048576) {
        snprintf(text, sizeof text, en ? "PS5 Cleanup uses %zu MB" : "PS5 Cleanup belegt %zu MB", eigen / 1048576); knapp = true;
    } else if (sceKernelAvailableFlexibleMemorySize && sceKernelAvailableFlexibleMemorySize(&fl) == 0 && fl < (size_t)100 * 1048576) {
        snprintf(text, sizeof text, en ? "only %zu MB free" : "nur noch %zu MB frei", fl / 1048576); knapp = true;
    }
    if (knapp) { *grund = text; klog_printf("PS5 Cleanup: SICHERHEITSSTOPP %s\n", text); }
    return knapp;
}
/* NEU 1.0.9 (da_Chris86 08.11.2026 08:02/08:20, private Ordner von Programmen wie Playden): einen Schritt als Besitzer ausführen. Root darf auf
 * der PS5 nicht in Ordner anderer Benutzer mit Rechten 0700 ("Root can't bypass permissions on the console", Playden). Darum: seteuid auf den
 * Besitzer, der eine Schritt, sofort zurück auf 0 - so wie Playden selbst (seteuid). Nur wenn PS5 Cleanup wirklich root ist (echte und
 * wirksame Kennung 0, siehe rechte_anheben) und nie auf root. Klappt das Zurückwechseln nicht: zugriff_rechte_kaputt - ab da verändert die
 * Zugriffsschicht nichts mehr und der Kern hört auf. Dass währenddessen keine andere Datei-Arbeit läuft, regelt die Zugriffsschicht
 * (zugriff_datei.c, Schreibsperre); dieser Riegel hält nur zwei Wechsel auseinander. In allen Fassungen: lesen als Besitzer verändert
 * nichts, löschen kann nur die echte Fassung. */
static pthread_mutex_t besitzer_m = PTHREAD_MUTEX_INITIALIZER;
static bool als_besitzer(int dfd, const char *name, unsigned uid, bool (*tu)(void *c), void *c)
{
    (void)dfd; (void)name;
    static int gemeldet = 0;
    if (uid == 0 || zugriff_rechte_kaputt) return false;
    pthread_mutex_lock(&besitzer_m);
    bool ok = false;
    if (getuid() != 0 || geteuid() != 0) {
        if (!gemeldet) { gemeldet = 1; klog_printf("PS5 Cleanup: Besitzer-Wechsel nicht möglich (uid %s, euid %s)\n", getuid() ? "nicht 0" : "0", geteuid() ? "nicht 0" : "0"); }
    } else if (seteuid((uid_t)uid) != 0) {
        if (!gemeldet) { gemeldet = 1; klog_printf("PS5 Cleanup: Wechsel auf den Besitzer eines Ordners nicht möglich: %s\n", strerror(errno)); }   /* ohne Nummer: sie ist die Kontonummer (Prüfung 784) */
    } else {
        ok = tu(c);
        int e = errno;
        if (seteuid(0) != 0 || geteuid() != 0) {
            zugriff_rechte_kaputt = true;
            klog_printf("PS5 Cleanup: SICHERHEITSSTOPP - nach dem Wechsel auf den Besitzer eines Ordners nicht zurück\n");
        }
        errno = e;
    }
    pthread_mutex_unlock(&besitzer_m);
    return ok;
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 15:12-15:27): läuft Playden? Seine Webseite (ab Werk an) antwortet auf 127.0.0.1:7031-7039 mit /api/status
 * (Quellcode leolobato/playden-ps5 src/web/service.cpp, server.h first_port/last_port). Beenden mit Playdens eigenem Befehl: POST /api/quit
 * mit "X-Playden-Action: quit" (Playden beendet sich wie mit "Quit Playden", wartet auf ein Spiel, das gerade eingerichtet wird). Nur diese
 * zwei Anfragen, nur an 127.0.0.1. Rückgabe: 1 = Antwort von Playden (bzw. beendet), 0 = keine Antwort (bzw. nicht beendet), -1 = Fehler. */
static int pl_anfrage(int port, bool beenden, char *antw, size_t al)
{
    antw[0] = 0;
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return -1;
    struct timeval z = { 2, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &z, sizeof z); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(0x7f000001);
    if (connect(c, (struct sockaddr *)&a, sizeof a) != 0) { int e = errno; close(c); return e == ECONNREFUSED ? 0 : -1; }
    char q[256];
    int ql = beenden ? snprintf(q, sizeof q, "POST /api/quit HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nX-Playden-Action: quit\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", port)
                     : snprintf(q, sizeof q, "GET /api/status HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nConnection: close\r\n\r\n", port);
    if (send(c, q, (size_t)ql, 0) != ql) { close(c); return -1; }
    size_t n = 0; ssize_t k = 0;
    while (n + 1 < al && (k = recv(c, antw + n, al - 1 - n, 0)) > 0) n += (size_t)k;
    bool fehler = k < 0;   /* Zeitüberschreitung oder abgebrochen (Codex-Prüfung 163 (2)) */
    antw[n] = 0; close(c);
    if (beenden) return strncmp(antw, "HTTP/1.1 202", 12) == 0 || strncmp(antw, "HTTP/1.0 202", 12) == 0 ? 1 : -1;
    /* nur Playden: Antwort 200 mit seinen Feldern ("kit_runtime", "redacted"). Codex-Prüfung 163 (2): eine unvollständige oder abgebrochene
     * Antwort ist unklar (-1) - nur eine vollständige Antwort eines anderen Programms zählt als "nicht Playden" (-2) */
    if ((!strncmp(antw, "HTTP/1.1 200", 12) || !strncmp(antw, "HTTP/1.0 200", 12)) && strstr(antw, "\"kit_runtime\"") && strstr(antw, "\"redacted\"")) return 1;
    {   /* Codex-Prüfung 164 (2): Antwort vollständig? Puffer voll oder weniger Inhalt als angekündigt = unklar */
        const char *kopf_ende = strstr(antw, "\r\n\r\n");
        if (n + 1 >= al) return -1;
        if (kopf_ende) {
            const char *cl = NULL;
            for (const char *q = antw; q && q < kopf_ende; q = strstr(q, "\r\n")) { q += 2; if (!strncasecmp(q, "Content-Length:", 15)) { cl = q + 15; break; } }
            if (cl && strtoul(cl, NULL, 10) > (unsigned long)(n - (size_t)(kopf_ende + 4 - antw))) return -1;
        }
    }
    if (fehler || n == 0 || !strstr(antw, "\r\n\r\n") || strncmp(antw, "HTTP/1.", 7) != 0 || strstr(antw, "\"kit_runtime\"") || strstr(antw, "layden")) return -1;
    return -2;
}
static int pl_port(int *unklar)   /* Port, auf dem Playden antwortet, 0 = keiner */
{
    char b[4096]; *unklar = 0;
    for (int p = 7031; p <= 7039; p++) { int r = pl_anfrage(p, false, b, sizeof b); if (r == 1) return p; if (r == -1) (*unklar)++; }
    return 0;
}
/* NEU 1.0.10 (Codex-Prüfung 163 (4)): läuft das Spiel mit dieser Kennung gerade? Wie spielstand_in_benutzung: seine Sandbox ist eingehängt
 * (/mnt/sandbox/<Kennung>_000/..., /mnt/sandbox/pfsmnt/<Kennung>-app0). 1 = ja, 0 = nein, -1 = nicht feststellbar. Nur lesen. */
#ifdef KERN_LOESCHEN
/* NEU 1.3: Einbindungen von ps4mount für dieses Spiel lösen. 0 = keine, 1 = gelöst, -1 = Spiel läuft / nicht prüfbar / ließ sich nicht lösen (nichts
 * verändert), -2 = ein Teil ist gelöst, ein Teil nicht (Codex-Prüfung 525 (3): das ist NICHT unverändert) */
static bool p4m_ziel(const struct statfs *m, const char *id)
{
    if (strncmp(m->f_mntfromname, "/system_data/ps4mount/", 22) != 0) return false;   /* nur ps4mounts eigene Ordner */
    char a1[48], a2[48], a3[48]; snprintf(a1, sizeof a1, "/user/app/%s", id); snprintf(a2, sizeof a2, "/user/patch/%s", id); snprintf(a3, sizeof a3, "/user/addcont/%s", id);
    const char *t = m->f_mntonname; size_t l3 = strlen(a3);
    return !strcmp(t, a1) || !strcmp(t, a2) || (!strncmp(t, a3, l3) && (t[l3] == 0 || t[l3] == '/'));
}
static int p4m_einbindungen_loesen(const char *id)
{
    if (!id || strlen(id) != 9) return -1;
    int gefunden = 0;
    for (int runde = 0; runde < 4; runde++) {   /* ps4mount kann mehrere Schichten übereinander legen (unmount_all_layers) */
        struct statfs *m = NULL; int n = getmntinfo(&m, MNT_NOWAIT);
        if (n <= 0 || !m) return gefunden ? -2 : -1;
        char ziele[8][96]; int z = 0;
        for (int i = n - 1; i >= 0 && z < 8; i--) if (p4m_ziel(&m[i], id)) { snprintf(ziele[z], sizeof ziele[z], "%s", m[i].f_mntonname); z++; }   /* zuletzt eingehängt zuerst */
        if (z == 0) break;
        if (runde == 0 && titel_laeuft(id) != 0) { sony_log(SP_EN ? "Tile %s: ps4mount mount left alone - the game is running or that could not be determined" : "Kachel %s: Einbindung von ps4mount nicht angefasst - das Spiel läuft oder das ließ sich nicht feststellen", id); return -1; }
        for (int j = 0; j < z; j++) {
            int r = unmount(ziele[j], 0), e = errno;
            sony_log(SP_EN ? "Tile %s: ps4mount mount %s %s" : "Kachel %s: Einbindung von ps4mount %s %s", id, ziele[j], r == 0 ? (SP_EN ? "released" : "gelöst") : strerror(e));
            if (r == 0) gefunden = 1;
        }
    }
    struct statfs *m = NULL; int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return gefunden ? -2 : -1;
    for (int i = 0; i < n; i++) if (p4m_ziel(&m[i], id)) return gefunden ? -2 : -1;   /* noch etwas eingehängt */
    return gefunden;
}
#endif
static int titel_laeuft(const char *id)
{
    size_t tl = id ? strlen(id) : 0;
    if (tl != 9) return -1;
    struct statfs *m = NULL;
    int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return -1;
    for (int i = 0; i < n; i++) {
        const char *nach = m[i].f_mntonname;
        if (strncmp(nach, "/mnt/sandbox/", 13) != 0) continue;
        for (const char *s = strstr(nach, id); s; s = strstr(s + 1, id))
            if ((s == nach || s[-1] == '/') && (s[tl] == '_' || s[tl] == '-' || s[tl] == '/' || s[tl] == 0)) return 1;
    }
    return 0;
}
#ifdef KERN_LOESCHEN
/* NEU 1.8 (#1736, da_Chris86 13.12.2026 "ist es allgemein?"; nachgestellt auf der Testkonsole FW 13.60 mit Kraken Mount 0.4.4):
 * Ein Hilfsprogramm (Kraken Mount, ShadowMount+) hängt beim Start eines Spiels eigene Ordner in dessen Spielbereich /mnt/sandbox/<ID>_NNN
 * (data, mnt/usb0, preinst/common/font, Bibliotheken) und nimmt sie nur wieder heraus, wenn es beim Schließen des Spiels noch läuft. War es
 * vorher beendet, bleiben sie stecken; Sony kann den Spielbereich dann nicht entfernen (Kernel-Protokoll "remains in FsSandbox root",
 * "Failed to rmdir"). Auf FW 13.60 lässt auch die PS5 selbst manchmal einen Spielbereich mit einer data-Einbindung stehen (ShadowMountPlus
 * #153/#163, Kraken Mount #156). titel_laeuft hielt das für ein laufendes Spiel - die Kachel blieb mit 451 "das Spiel läuft gerade" stehen.
 * Jetzt: läuft nachweislich kein Programm des Titels, werden NUR die Einbindungen innerhalb seines Spielbereichs gelöst - die tiefsten
 * zuerst, nie erzwungen (unmount ohne MNT_FORCE); gelöscht wird darin nichts, nur die Ansicht verschwindet (die echten Ordner wie /data oder
 * der USB-Stick bleiben unberührt). Geht eine nicht heraus: sofort aufhören. Läuft ein Programm des Titels oder lässt sich das nicht
 * feststellen: nichts anfassen (Kraken Mount #156: Einbindungen festhalten, WÄHREND die PS5 ein Spiel abbaut, schaltete dort eine Konsole
 * aus - darum erst, wenn das Spiel weg ist). Das Lösen verändert nichts Bleibendes (Einbindungen verschwinden auch beim Neustart) - darum
 * setzt es sony_g_loesen nicht (das meint die Verknüpfung der Kachel im Systemordner); es steht im Protokoll. */
#include <sys/user.h>
int sceKernelGetAppInfo(pid_t pid, void *info);   /* wie start/app_kachel.c app_titel (SDK samples/ps) */
static int proz_titel(int pid, char *t, size_t n)   /* Titel-Nummer eines Prozesses (Muster AAAA00000), 1 = gelesen */
{
    unsigned char b[256]; memset(b, 0, sizeof b);
    if (n) t[0] = 0;
    if (sceKernelGetAppInfo((pid_t)pid, b) != 0) return 0;
    for (size_t i = 0; i + 9 <= sizeof b; i++) {
        int ok = 1;
        for (int k = 0; k < 9 && ok; k++) ok = k < 4 ? (b[i + k] >= 'A' && b[i + k] <= 'Z') : (b[i + k] >= '0' && b[i + k] <= '9');
        if (ok && (i + 9 == sizeof b || b[i + 9] < '0' || b[i + 9] > '9')) { snprintf(t, n, "%.9s", (const char *)b + i); return 1; }
    }
    return 0;
}
/* läuft ein Programm des Titels? 1 = ja, 0 = nein, -1 = nicht feststellbar (Liste nicht lesbar, kein einziger Titel lesbar, oder ein
 * Spielprogramm "eboot", dessen Titel sich nicht lesen lässt) */
static int titel_prozess(const char *id)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || n == 0) return -1;
    n += n / 4 + 4096;
    unsigned char *b = malloc(n);
    if (!b) return -1;
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { free(b); return -1; }
    int erg = 0, unklar = 0, gelesen = 0;
    for (size_t q = 0; q + sizeof(struct kinfo_proc) <= n; ) {
        struct kinfo_proc *ki = (struct kinfo_proc *)(b + q);
        if (ki->ki_structsize <= 0 || q + (size_t)ki->ki_structsize > n) { unklar = 1; break; }
        q += (size_t)ki->ki_structsize;
        char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
        char t[16];
        if (proz_titel((int)ki->ki_pid, t, sizeof t)) { gelesen++; if (!strcmp(t, id)) { erg = 1; break; } }
        else if (strstr(nm, "eboot") || strstr(nm, id)) unklar = 1;
    }
    free(b);
    if (erg) return 1;
    return unklar || gelesen == 0 ? -1 : 0;
}
#define REST_MAX 48
/* Prüfung 670 (1): Fingerabdruck der Einbindungen unter vor (/mnt/sandbox/<ID>_) - 0 = keine, -1 (als unsigned) = Liste nicht lesbar */
static unsigned long rest_signatur(const char *vor, int vl)
{
    struct statfs *m = NULL; int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return (unsigned long)-1;
    unsigned long h = 5381; int anz = 0;
    for (int i = 0; i < n; i++) {
        if (vl <= 0 || strncmp(m[i].f_mntonname, vor, (size_t)vl) != 0) continue;
        for (const char *c = m[i].f_mntonname; *c; c++) h = h * 33 + (unsigned char)*c;
        h = h * 33 + '|'; anz++;
    }
    return anz ? (h | 1) : 0;
}
/* wie titel_laeuft, löst vorher aber hängengebliebene Einbindungen im Spielbereich eines nicht laufenden Titels.
 * 1 = Spiel läuft (oder ob ein Programm läuft, ließ sich nicht feststellen), 0 = frei, -1 = Einhängeliste nicht lesbar,
 * 2 = kein Programm des Titels läuft, aber eine Einbindung hängt weiter fest */
static int titel_laeuft_rest(const char *id)
{
    rest_geloest = 0;
    int lf = titel_laeuft(id);
    if (lf != 1) return lf;
    int pr = titel_prozess(id);
    if (pr != 0) {
        if (pr < 0) sony_log(SP_EN ? "Tile %s: its game area is still mounted; whether a program of the title runs could not be determined - left alone"
                                   : "Kachel %s: sein Spielbereich ist noch eingehängt; ob ein Programm des Titels läuft, ließ sich nicht feststellen - nicht angefasst", id);
        return 1;
    }
    char vor[32]; int vl = snprintf(vor, sizeof vor, "/mnt/sandbox/%s_", id);
    /* Prüfung 670 (1): "kein Programm mehr" heißt noch nicht "Rest" - gerade beendete Spiele (auch von PS5 Cleanup selbst, plattform_titel_beenden)
     * baut die PS5 noch ab (ShadowMountPlus #163: bis etwa 10 s). Darum erst lösen, wenn sich die Einbindungen im Spielbereich 5 s lang nicht
     * mehr ändern; verschwindet er von selbst, ist nichts zu tun. Ändert sich nach 20 s noch immer etwas: nichts anfassen. */
    {
        unsigned long alt = 0; int gleich = 0; bool ruhig = false;
        for (int t = 0; t < 20; t++) {
            unsigned long sg = rest_signatur(vor, vl);
            if (sg == (unsigned long)-1) return -1;
            if (sg == 0) { ruhig = true; break; }
            if (t > 0 && sg == alt) { if (++gleich >= 5) { ruhig = true; break; } } else gleich = 0;
            alt = sg; sleep(1);
        }
        lf = titel_laeuft(id);
        if (lf != 1) return lf;   /* von selbst frei geworden */
        if (!ruhig) { sony_log(SP_EN ? "Tile %s: the mounts in its game area are still changing - left alone" : "Kachel %s: die Einbindungen in seinem Spielbereich ändern sich noch - nicht angefasst", id); return 1; }
        if (titel_prozess(id) != 0) return 1;
    }
    sony_log(SP_EN ? "Tile %s: no program of the title is running, but mounts are left in its game area - releasing them (not forced, nothing inside is deleted)"
                   : "Kachel %s: kein Programm des Titels läuft, aber in seinem Spielbereich hängen noch Einbindungen - werden gelöst (nicht erzwungen, darin wird nichts gelöscht)", id);
    bool halt = false, lief = false; int geloest = 0;
    for (int runde = 0; runde < 4 && !halt; runde++) {
        struct statfs *m = NULL; int n = getmntinfo(&m, MNT_NOWAIT);
        if (n <= 0 || !m) break;
        char z[REST_MAX][256], von[REST_MAX][96]; int tf[REST_MAX], ord[REST_MAX], anz = 0;
        for (int i = n - 1; i >= 0 && anz < REST_MAX; i--) {   /* zuletzt eingehängt zuerst */
            const char *nach = m[i].f_mntonname;
            if (vl <= 0 || strncmp(nach, vor, (size_t)vl) != 0) continue;
            snprintf(z[anz], sizeof z[anz], "%s", nach); snprintf(von[anz], sizeof von[anz], "%s", m[i].f_mntfromname);
            int t = 0; for (const char *s = nach; *s; s++) if (*s == '/') t++;
            tf[anz] = t; ord[anz] = anz; anz++;
        }
        if (anz == 0) break;
        for (int i = 1; i < anz; i++) { int x = ord[i], j = i - 1; while (j >= 0 && tf[ord[j]] < tf[x]) { ord[j + 1] = ord[j]; j--; } ord[j + 1] = x; }   /* tiefste zuerst, sonst Reihenfolge behalten */
        if (titel_prozess(id) != 0) { sony_log(SP_EN ? "Tile %s: a program of the title is running now (or that could not be determined) - stopped" : "Kachel %s: jetzt läuft ein Programm des Titels (oder das ließ sich nicht feststellen) - aufgehört", id); halt = lief = true; break; }
        for (int k = 0; k < anz; k++) {
            const char *p = z[ord[k]];
            int r = unmount(p, 0), e = errno;
            sony_log(SP_EN ? "Tile %s: leftover mount %s (from %s) %s" : "Kachel %s: hängengebliebene Einbindung %s (von %s) %s", id, p, von[ord[k]], r == 0 ? (SP_EN ? "released" : "gelöst") : strerror(e));
            if (r != 0) { halt = true; break; }
            geloest++;
        }
    }
    rest_geloest = geloest;
    lf = titel_laeuft(id);
    if (lf == 1 && lief) return 1;   /* Prüfung 670 (3): dann stimmt "das Spiel läuft nicht" nicht */
    if (lf == 0) { sony_log(SP_EN ? "Tile %s: game area free again (%d mount(s) released)" : "Kachel %s: Spielbereich wieder frei (%d Einbindung(en) gelöst)", id, geloest); return 0; }
    if (lf == 1) {
        struct statfs *m = NULL; int n = getmntinfo(&m, MNT_NOWAIT);
        for (int i = 0; i < n && m; i++) if (!strncmp(m[i].f_mntonname, "/mnt/sandbox/", 13) && strstr(m[i].f_mntonname, id))
            sony_log(SP_EN ? "Tile %s: still mounted: %s (from %s)" : "Kachel %s: noch eingehängt: %s (von %s)", id, m[i].f_mntonname, m[i].f_mntfromname);
        return 2;
    }
    return lf;
}
#endif
/* NEU 1.0.10 (Codex-Prüfung 163 (3)): nimmt 127.0.0.1:port Verbindungen an? (ps4mount hält 9032, solange es läuft) 1 = ja, 0 = abgewiesen, -1 = unklar */
static int port_belegt(int port);
#ifdef KERN_LOESCHEN
/* NEU 1.0.10 (da_Chris86 12.11.2026 21:56, TabShifter TBSH00001): Homebrew-Kachel aus Sonys Datenbank austragen, nachdem Sony abgelehnt hat
 * (kern_loeschen.c kachel_db_weg, zugriff.h "SITE KACHEL-DB"). Nie die eigene Kachel. Läuft das Programm der Kachel gerade (ihre Adresse
 * http://127.0.0.1:<Port> bzw. localhost nimmt an), wird nichts geändert - es könnte die Kachel sofort wieder anlegen oder noch benutzen. */
/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40, Zusatzinhalte): siehe kern/zugriff.h "SITE ZUSATZ". Sonys Liste addcont.db wird nur gelesen
 * (db_addcont_angaben, geprüfte Kopie im Speicher); ausgetragen wird nur über Sonys Dienst, danach wird nachgesehen. */
#define ZUSATZ_MAX 64
typedef struct { const char *id, *name; int n, mehr; char nm[ZUSATZ_MAX][40]; char cid[ZUSATZ_MAX][64]; } zusatz_liste;
static void zusatz_zeile(void *c, const char *t, const char *f, const char *w)
{
    zusatz_liste *z = c;
    if (strcmp(f, "ZUSATZ") != 0 || strcmp(t, z->id) != 0) return;
    const char *tab = strchr(w, '\t');
    size_t ln = tab ? (size_t)(tab - w) : strlen(w);
    if (z->name && (strlen(z->name) != ln || strncmp(w, z->name, ln) != 0)) return;
    if (z->n >= ZUSATZ_MAX || ln == 0 || ln >= sizeof z->nm[0]) { z->mehr++; return; }
    memcpy(z->nm[z->n], w, ln); z->nm[z->n][ln] = 0;
    snprintf(z->cid[z->n], sizeof z->cid[0], "%s", tab ? tab + 1 : "");
    z->n++;
}
/* -1 = nicht lesbar (*g), sonst Anzahl der Einträge für id (und name) */
static int zusatz_lesen(arena *a, zusatz_liste *z, const char **g)
{
    z->n = 0; z->mehr = 0;
    int r = db_addcont_angaben(a, plattform_db_ordner(), zusatz_zeile, z, g);
    if (r < 0) return -1;
    if (z->mehr) { *g = SA("mehr Einträge als erwartet", "more entries than expected"); return -1; }
    return z->n;
}
static antwort zusatz(arena *a, const char *arg, bool nur_pruefen)
{
    char id[10]; snprintf(id, sizeof id, "%.9s", arg);
    const char *name = strlen(arg) > 10 ? arg + 10 : NULL;
    if (!strcmp(id, SO_ID)) return sony_antwort(a, 550, SA("550 eigene Kennung - nie", "550 own ID - never"));
    zusatz_liste z; memset(&z, 0, sizeof z); z.id = id; z.name = name;
    const char *g = "";
    int n = zusatz_lesen(a, &z, &g);
    if (n < 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Sonys Zusatzinhalt-Liste (addcont.db) ließ sich nicht prüfen (%s) - nichts geändert", "550 Sony's add-on list (addcont.db) could not be checked (%s) - nothing changed"), g));
    if (n == 0) return sony_antwort(a, 226, SA("226 Sony führt keinen Zusatzinhalt dazu", "226 Sony lists no add-on for it"));
    if (nur_pruefen) return sony_antwort(a, 200, a_fmt(a, SA("200 Sony führt %d Zusatzinhalt(e)", "200 Sony lists %d add-on(s)"), n));
    if (sony_gestoert) return sony_antwort(a, 550, SA("550 Sonys Dienst hat in dieser Sitzung schon einmal nicht geantwortet - nichts geändert", "550 Sony's service already failed to respond once in this session - nothing changed"));
    {
        int e = 0, b = sony_bereit(&e);
        if (b == 0) return sony_antwort(a, 550, SA("550 Sonys Dienst antwortet nicht (Initialisierung, 10 s) - nichts geändert", "550 Sony's service does not respond (initialization, 10 s) - nothing changed"));
        if (b < 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Dienst nicht verfügbar 0x%08X - nichts geändert", "550 service not available 0x%08X - nothing changed"), (unsigned)e));
    }
    unsigned letzter = 0; int ok = 0;
    for (int i = 0; i < z.n; i++) {
        int e = 0;
        /* Codex-Prüfung 173 (2): keine Antwort - Sony kann schon dabei sein; das ist nie "unverändert", sondern offen (551, teilweise) */
        if (!sony_rufe2(3, id, z.nm[i], 30000, &e, NULL)) return sony_antwort_art(a, 551, a_fmt(a, SA("551 Sony antwortet nicht (Zusatzinhalt %s, 30 s) - ob Sony ihn noch austrägt, ist offen", "551 Sony does not respond (add-on %s, 30 s) - whether Sony still removes it is open"), z.nm[i]), ANTW_ANGENOMMEN);
        sony_log(SP_EN ? "Add-on %s/%s: Sony removal by name -> 0x%08X" : "Zusatzinhalt %s/%s: Sony austragen über den Namen -> 0x%08X", id, z.nm[i], (unsigned)e);
        if (e && z.cid[i][0]) {   /* wie ps4mount: dann über die content_id */
            int e2 = 0;
            if (!sony_rufe2(3, id, z.cid[i], 30000, &e2, NULL)) return sony_antwort_art(a, 551, a_fmt(a, SA("551 Sony antwortet nicht (Zusatzinhalt %s, 30 s) - ob Sony ihn noch austrägt, ist offen", "551 Sony does not respond (add-on %s, 30 s) - whether Sony still removes it is open"), z.nm[i]), ANTW_ANGENOMMEN);
            sony_log(SP_EN ? "Add-on %s/%s: Sony removal via %s -> 0x%08X" : "Zusatzinhalt %s/%s: Sony austragen über %s -> 0x%08X", id, z.nm[i], z.cid[i], (unsigned)e2);
            if (!e2) e = 0;
        }
        if (e) letzter = (unsigned)e; else ok++;
    }
    /* nachsehen: steht noch einer in Sonys Liste? (bis 30 s - Sony trägt im Hintergrund aus) */
    int rest = -1;
    for (int t = 0; t < 30; t++) {
        zusatz_liste z2; memset(&z2, 0, sizeof z2); z2.id = id; z2.name = name;
        const char *g2 = "";
        rest = zusatz_lesen(a, &z2, &g2);
        if (rest == 0) break;
        sony_warte(1000);
    }
    if (rest == 0) return sony_antwort(a, 200, a_fmt(a, SA("200 ausgetragen: %d", "200 removed: %d"), z.n));
    if (rest < 0) return sony_antwort(a, ok ? 551 : 550, ok ? SA("551 ob Sony die Zusatzinhalte ausgetragen hat, ließ sich nicht prüfen", "551 whether Sony removed the add-ons could not be checked") : SA("550 ob Sony die Zusatzinhalte ausgetragen hat, ließ sich nicht prüfen", "550 whether Sony removed the add-ons could not be checked"));
    /* Codex-Prüfung 172 (2): ein Teil ist schon weg -> 551 (teilweise), nicht "nichts geändert" */
    /* Codex-Prüfung 296 (2): Sony hat angenommen und nichts abgelehnt, die Einträge stehen nach 30 s aber noch da - Sony kann noch austragen,
     * das ist offen (551), nicht "unverändert" (wie oben bei keiner Antwort, Codex-Prüfung 173) */
    int code = (rest < z.n || (!letzter && ok)) ? 551 : 550;
    return sony_antwort_art(a, code, letzter ? a_fmt(a, SA("%d Sony hat %d von %d Zusatzinhalt(en) nicht ausgetragen (0x%08X)", "%d Sony did not remove %d of %d add-on(s) (0x%08X)"), code, rest, z.n, letzter)
                                         : a_fmt(a, SA("%d Sony hat angenommen, %d von %d Zusatzinhalt(en) stehen nach 30 s aber noch in Sonys Liste", "%d Sony accepted, but %d of %d add-on(s) are still in Sony's list after 30 s"), code, rest, z.n), letzter ? 0u : ANTW_ANGENOMMEN);
}
static antwort kachel_db(arena *a, const char *id, bool nur_pruefen)
{
    if (!strcmp(id, SO_ID) || !strcmp(id, "PSCL00002")) return sony_antwort(a, 550, SA("550 PS5 Cleanup läuft gerade über diese App", "550 PS5 Cleanup is running through this app right now"));
    char g[1200] = "", v[300] = ""; int z = 0;
    /* NEU 1.7 (K8): liegt an keinem Ort mehr eine Datei der Kachel, zählt ihre Paket-Kennung nicht (spielstand_db.c kachel_db_austragen | 2) */
    const char *wo = ""; int ohne = rest_kein_spiel(a, id, &wo) == 1 ? 2 : 0;
    int r = kachel_db_austragen(plattform_db_ordner(), id, 1 | ohne, &z, g, sizeof g, v, sizeof v);
    if (r != 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", g));
    const char *p = !strncmp(v, "http://127.0.0.1:", 17) ? v + 17 : !strncmp(v, "http://localhost:", 17) ? v + 17 : NULL;
    if (p) {
        int port = atoi(p);
        int b = port > 0 && port < 65536 ? port_belegt(port) : -1;
        if (b != 0) return sony_antwort(a, 550, a_fmt(a, b == 1 ? SA("550 das Programm der Kachel läuft gerade (antwortet auf Port %d) - erst beenden, nichts geändert", "550 the tile's program is running right now (answers on port %d) - close it first, nothing changed")
                                                                 : SA("550 ob das Programm der Kachel gerade läuft, ließ sich nicht prüfen (Port %d) - nichts geändert", "550 whether the tile's program is running could not be checked (port %d) - nothing changed"), port));
    }
    if (nur_pruefen) return sony_antwort(a, 200, a_fmt(a, "200 %s", g));
    r = kachel_db_austragen(plattform_db_ordner(), id, 0 | ohne, &z, g, sizeof g, NULL, 0);
    sony_log(SP_EN ? "Tile %s from Sony's database: %s" : "Kachel %s aus Sonys Datenbank: %s", id, g);
    return sony_antwort(a, r == 0 ? 200 : 550, a_fmt(a, "%d %s", r == 0 ? 200 : 550, g));
}
/* NEU 1.1 (Codex-Prüfung 328, zugriff.h "SITE EINGETRAGEN?"): führt Sony die Kennung noch - im Menü oder in app.db? Nur lesen. */
static antwort eingetragen_frage(arena *a, const char *id)
{
    if (!id || strlen(id) != 9) return sony_antwort(a, 550, SA("550 Kennung ungültig", "550 invalid ID"));
    if (sony_gestoert) return sony_antwort(a, 550, SA("550 Sonys Dienst hat in dieser Sitzung schon einmal nicht geantwortet", "550 Sony's service already failed to respond once in this session"));
    { int e = 0, b = sony_bereit(&e); if (b <= 0) return sony_antwort(a, 550, SA("550 Sonys Dienst ist nicht bereit", "550 Sony's service is not ready")); }
    int v = sony_eingetragen(id);
    if (v == 1) return sony_antwort(a, 200, SA("200 im PS5-Menü eingetragen", "200 listed in the PS5 menu"));
    if (v != 0) return sony_antwort(a, 550, SA("550 ob die Kennung eingetragen ist, ließ sich nicht prüfen", "550 whether the ID is listed could not be checked"));
    const char *g = "";
    int in_db = db_kennung_in_appdb(a, plattform_db_ordner(), id, &g);
    if (in_db == 0) return sony_antwort(a, 226, SA("226 weder im PS5-Menü noch in app.db", "226 neither in the PS5 menu nor in app.db"));
    if (in_db == 1) return sony_antwort(a, 200, SA("200 steht in app.db", "200 listed in app.db"));
    return sony_antwort(a, 550, a_fmt(a, SA("550 app.db ließ sich nicht prüfen (%s)", "550 app.db could not be checked (%s)"), g));
}
/* NEU 1.1 (zugriff.h "SITE UPDATE"; da_Chris86 15.11.2026, Vorbild ps5upload register.c uninstall_patch / storage_cleanup.c Kategorie A):
 * Update eines installierten Spiels über Sonys Dienst entfernen, danach warten, bis der Update-Ordner weg ist (bis 5 Minuten). Ist das Spiel
 * bei Sony gar nicht installiert, ist das Update nur noch ein Rest (226 - die Dateien löscht der Kern selbst, wie ps5upload Kategorie B). */
static antwort update_entfernen(arena *a, const char *pfad, bool nur_pruefen)
{
    const char *sl = pfad ? strrchr(pfad, '/') : NULL;
    if (!sl || strlen(sl + 1) != 9) return sony_antwort(a, 550, SA("550 keine Kennung", "550 no ID"));
    char id[10]; snprintf(id, sizeof id, "%s", sl + 1);
    if (!strcmp(id, SO_ID) || !strcmp(id, "PSCL00002")) return sony_antwort(a, 550, SA("550 eigene Kennung - nie", "550 own ID - never"));
    if (sony_gestoert) return sony_antwort(a, 550, SA("550 Sonys Dienst hat in dieser Sitzung schon einmal nicht geantwortet - nichts geändert", "550 Sony's service already failed to respond once in this session - nothing changed"));
    {
        int e = 0, b = sony_bereit(&e);
        if (b == 0) return sony_antwort(a, 550, SA("550 Sonys Dienst antwortet nicht (Initialisierung, 10 s) - nichts geändert", "550 Sony's service does not respond (initialization, 10 s) - nothing changed"));
        if (b < 0) return sony_antwort(a, 550, a_fmt(a, SA("550 Dienst nicht verfügbar 0x%08X - nichts geändert", "550 service not available 0x%08X - nothing changed"), (unsigned)e));
    }
    int da = sony_eingetragen(id);
    if (da == -2) return sony_antwort(a, 550, SA("550 Sonys Dienst antwortet nicht (Statusabfrage, 5 s) - nichts geändert", "550 Sony's service does not respond (status query, 5 s) - nothing changed"));
    if (da == 0) return sony_antwort(a, 226, SA("226 das Spiel ist bei Sony nicht installiert - das Update ist nur noch ein Rest", "226 the game is not installed according to Sony - the update is only a leftover"));
    if (da < 0) return sony_antwort(a, 550, SA("550 ob das Spiel installiert ist, ließ sich nicht prüfen - nichts geändert", "550 whether the game is installed could not be checked - nothing changed"));
    if (nur_pruefen) return sony_antwort(a, 200, SA("200 über Sony entfernbar", "200 removable via Sony"));
    int e = 0;
    if (!sony_rufe2(4, id, NULL, 30000, &e, NULL)) return sony_antwort_art(a, 551, SA("551 Sony antwortet nicht (Update, 30 s) - der Auftrag ist vielleicht schon angenommen, Sony kann das Update noch entfernen", "551 Sony does not respond (update, 30 s) - the request may already be accepted, Sony may still remove the update"), ANTW_ANGENOMMEN);
    sony_log(SP_EN ? "Update %s: removal via Sony -> 0x%08X" : "Update %s: über Sony entfernen -> 0x%08X", id, (unsigned)e);
    if (e) return sony_antwort(a, 550, a_fmt(a, SA("550 Sony hat das Update nicht entfernt (0x%08X)", "550 Sony did not remove the update (0x%08X)"), (unsigned)e));
    struct stat st;
    for (int t = 0; t < 300 && stat(pfad, &st) == 0; t++) sony_warte(1000);
    if (stat(pfad, &st) == 0) return sony_antwort_art(a, 551, SA("551 Sony hat angenommen, der Update-Ordner ist nach 5 Minuten aber noch da", "551 Sony accepted, but the update folder is still there after 5 minutes"), ANTW_ANGENOMMEN);
    /* Codex-Prüfung 323: nur ein nachgewiesenes Fehlen (ENOENT) zählt als entfernt - sonst ist offen, ob der Ordner noch da ist */
    if (errno != ENOENT) return sony_antwort_art(a, 551, a_fmt(a, SA("551 Sony hat angenommen, ob der Update-Ordner weg ist, ließ sich nicht prüfen (%s)", "551 Sony accepted, but whether the update folder is gone could not be checked (%s)"), strerror(errno)), ANTW_ANGENOMMEN);
    return sony_antwort(a, 200, SA("200 Update über Sony entfernt", "200 update removed via Sony"));
}
#endif
static int port_belegt(int port)
{
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return -1;
    struct timeval z = { 2, 0 };
    setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(0x7f000001);
    int r = connect(c, (struct sockaddr *)&a, sizeof a) == 0 ? 1 : errno == ECONNREFUSED ? 0 : -1;
    close(c);
    return r;
}
static int playden_web(arena *a, bool beenden, const char **text)
{
    int unklar = 0, p = pl_port(&unklar);
    if (!beenden) {
        *text = p ? a_fmt(a, SA("Playden antwortet auf Port %d", "Playden answers on port %d"), p) : unklar ? a_fmt(a, SA("keine Antwort von Playden (%d Ports ohne klare Antwort)", "no answer from Playden (%d ports without a clear answer)"), unklar) : SA("keine Antwort von Playden", "no answer from Playden");
        klog_printf("PS5 Cleanup: Playden-Prüfung: %s\n", *text);
        return p ? 1 : unklar ? -1 : 0;
    }
    if (!p && unklar) { *text = SA("ob Playden läuft, ließ sich nicht feststellen", "whether Playden is running could not be determined"); return 0; }   /* Codex-Prüfung 164 (1) */
    if (!p) { *text = SA("Playden war schon zu", "Playden was already closed"); return 1; }
    char b[1024];
    int r = pl_anfrage(p, true, b, sizeof b);
    klog_printf("PS5 Cleanup: Playden beenden (Port %d): %s\n", p, r == 1 ? "angenommen" : "abgelehnt");
    if (r != 1) { *text = SA("Playden hat den Befehl zum Beenden nicht angenommen", "Playden did not accept the command to quit"); return 0; }
    for (int i = 0; i < 120; i++) {   /* Playden wartet evtl. auf ein Spiel, das gerade eingerichtet wird */
        sleep(1);
        int u2 = 0;
        if (!pl_port(&u2) && !u2) { sleep(2); if (!pl_port(&u2) && !u2) { *text = a_fmt(a, SA("Playden hat sich nach %d s beendet", "Playden quit after %d s"), i + 3); klog_printf("PS5 Cleanup: %s\n", *text); return 1; } }
    }
    *text = SA("Playden hat sich nach 120 s nicht beendet", "Playden did not quit after 120 s");
    return 0;
}
#ifdef WEG_DIAGNOSE
/* NEU 1.1.1 (da_Chris86 17.11.2026: "eine ausschließlich lesende Diagnosefassung für Firmware 13.20 ... unkompliziert und ungefährlich").
 * Rückmeldungen #9 (FW 13.20), #13 und #15 (FW 13.60): jedes Löschen scheiterte schon beim Weg zum Ziel. Diese Fassung kann nichts löschen
 * (Fassung ohne KERN_LOESCHEN, Schreibsperre in Kern und Oberfläche) und geht nach dem Ermitteln der Konsole genau den Weg, den das Löschen
 * öffnet - Ordner für Ordner, wie eltern_oeffnen -, und schreibt jeden Aufruf ins Protokoll: ROH = so, wie der PS5-Kern antwortet
 * (Rückgabewert rax und Carry-Flag; Carry 1 = Fehler, rax = Fehlernummer) - genau das, was die SDK-Stubs bis 1.1 als "Datei-Griff"
 * weitergaben. Benutzt nur: open/openat lesend (O_RDONLY), fstat, fstatat, fstatfs, close - nichts davon verändert etwas.
 * Bei einem Fehler zusätzlich Gegenproben (ohne O_NOFOLLOW, ohne O_CLOEXEC, ohne O_DIRECTORY, ganzer Pfad über openat, ganzer Pfad über
 * open aus Sonys Bibliothek), damit klar wird, welcher Teil des Aufrufs abgelehnt wird. Ein Griff wird nur geschlossen, wenn der Kern
 * ihn ohne Carry-Flag geliefert hat (also wirklich unserer ist). */
static void (*wd_zeile)(void *c, const char *t); static void *wd_c;
static void wd(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void wd(const char *fmt, ...) { char t[700]; va_list v; va_start(v, fmt); vsnprintf(t, sizeof t, fmt, v); va_end(v); wd_zeile(wd_c, t); }
static const char *wd_err(long r, int cf) { return cf ? strerror((int)r) : "ok"; }
/* ein openat roh, mit Ausgabe; liefert den Griff (>= 0) nur, wenn der Kern ihn ohne Fehler geliefert hat */
static int wd_openat(int fd, const char *ort, const char *name, int fl, const char *was)
{
    int cf = 0; long r = ps5c_roh(499, fd, (long)name, fl, 0, &cf);
    wd("   %s openat(%s, \"%s\", 0x%x) ROH rax=%ld carry=%d (%s)", was, ort, name, fl, r, cf, wd_err(r, cf));
    return cf ? -1 : (int)r;
}
static void wd_ansehen(int fd, const char *wer)
{
    struct stat st; struct statfs sf; int cf = 0; long r;
    memset(&st, 0, sizeof st);
    errno = 0; int r2 = fstat(fd, &st);   /* fstat kommt aus Sonys Bibliothek (wertet Fehler richtig aus) */
    wd("   fstat(%s) Sony = %d errno %d  Geraet %llu Knoten %llu Art %o Besitzer %u Rechte %o", wer, r2, r2 ? errno : 0,
       (unsigned long long)st.st_dev, (unsigned long long)st.st_ino, (unsigned)(st.st_mode & S_IFMT), (unsigned)st.st_uid, (unsigned)(st.st_mode & 07777));
    cf = 0; r = ps5c_roh(397, fd, (long)&sf, 0, 0, &cf);
    if (cf) wd("   fstatfs(%s) ROH rax=%ld carry=1 (%s)", wer, r, wd_err(r, cf));
    else wd("   fstatfs(%s) ROH rax=%ld carry=0  Dateisystem %s auf %s von %s", wer, r, sf.f_fstypename, sf.f_mntonname, sf.f_mntfromname);
}
static void wd_weg(const char *pfad)
{
    wd("== Weg zu %s", pfad);
    errno = 0;
    int fd = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    wd("   open(\"/\") Sony = %d errno %d (%s)", fd, fd < 0 ? errno : 0, fd < 0 ? strerror(errno) : "ok");
    if (fd < 0) return;
    wd_ansehen(fd, "/");
    char ort[512] = "/", kopie[512]; snprintf(kopie, sizeof kopie, "%s", pfad);
    char *sp = NULL;
    for (char *teil = strtok_r(kopie, "/", &sp); teil; teil = strtok_r(NULL, "/", &sp)) {
        struct stat ks; int cf = 0;
        long r = ps5c_roh(493, fd, (long)teil, (long)&ks, AT_SYMLINK_NOFOLLOW, &cf);
        wd("   fstatat(%s, \"%s\", NOFOLLOW) ROH rax=%ld carry=%d (%s)%s", ort, teil, r, cf, wd_err(r, cf),
           cf ? "" : (S_ISLNK(ks.st_mode) ? "  -> Verknüpfung" : S_ISDIR(ks.st_mode) ? "  -> Ordner" : "  -> keine Ordner"));
        int nfd = wd_openat(fd, ort, teil, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC, "wie beim Löschen:");
        char weiter[512]; snprintf(weiter, sizeof weiter, "%s%s%s", ort, strcmp(ort, "/") ? "/" : "", teil);
        if (nfd < 0) {
            wd("   -> abgelehnt. Gegenproben:");
            int g;
            if ((g = wd_openat(fd, ort, teil, O_RDONLY | O_DIRECTORY | O_CLOEXEC, "ohne NOFOLLOW:")) >= 0) close(g);
            if ((g = wd_openat(fd, ort, teil, O_RDONLY | O_DIRECTORY | O_NOFOLLOW, "ohne CLOEXEC:")) >= 0) close(g);
            if ((g = wd_openat(fd, ort, teil, O_RDONLY | O_NOFOLLOW | O_CLOEXEC, "ohne DIRECTORY:")) >= 0) close(g);
            if ((g = wd_openat(fd, ort, teil, O_RDONLY, "nur RDONLY:")) >= 0) close(g);
            if ((g = wd_openat(AT_FDCWD, "AT_FDCWD", weiter, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC, "ganzer Pfad:")) >= 0) close(g);
            errno = 0; g = open(weiter, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            wd("   ganzer Pfad über Sonys open(\"%s\") = %d errno %d (%s)", weiter, g, g < 0 ? errno : 0, g < 0 ? strerror(errno) : "ok");
            if (g >= 0) { wd_ansehen(g, weiter); close(g); }
            close(fd);
            return;
        }
        wd_ansehen(nfd, weiter);
        struct stat ns;
        if (!cf && fstat(nfd, &ns) == 0) wd("   derselbe Ordner wie angesehen: %s", (ns.st_dev == ks.st_dev && ns.st_ino == ks.st_ino) ? "ja" : "NEIN");
        close(fd); fd = nfd; snprintf(ort, sizeof ort, "%s", weiter);
    }
    close(fd);
    wd("   -> ganzer Weg geöffnet");
}
static void wegdiagnose(void (*zeile)(void *c, const char *t), void *c)
{
    wd_zeile = zeile; wd_c = c;
    wd("WEG-DIAGNOSE 1.1.1 (nur lesen - diese Fassung kann nichts löschen)");
    wd("Prozess: pid %d uid %d euid %d gid %d", (int)getpid(), (int)getuid(), (int)geteuid(), (int)getgid());
    uint8_t caps[16];
    if (kernel_get_ucred_caps(getpid(), caps) == 0) wd("Rechte (caps): %02x %02x %02x %02x %02x %02x %02x %02x", caps[0], caps[1], caps[2], caps[3], caps[4], caps[5], caps[6], caps[7]);
    /* NEU 18.11.2026 (Vergleich mit ps5upload, läuft auf FW 13.60: setzt Wurzel- UND Gefängnis-Verzeichnis seines Prozesses auf die echte
     * Wurzel; unser Lader start/fremd/websrv/elfldr.c setzt das Gefängnis-Verzeichnis auf 0 und elfldr_exec stellt danach die Werte des
     * Trägerprozesses wieder her). Nur lesen (Kernel-Speicher lesen), ändert nichts. */
    {
        unsigned long rv = (unsigned long)kernel_get_root_vnode();
        unsigned long rd = (unsigned long)kernel_get_proc_rootdir(getpid()), jd = (unsigned long)kernel_get_proc_jaildir(getpid());
        wd("Prozess-Wurzel: echte Wurzel %#lx  Wurzel-Verzeichnis %#lx (%s)  Gefängnis-Verzeichnis %#lx (%s)", rv, rd,
           !rv ? "nicht lesbar" : rd == rv ? "= echte Wurzel" : "ANDERS", jd, !rv ? "nicht lesbar" : jd == rv ? "= echte Wurzel" : jd == 0 ? "leer" : "ANDERS");
        struct stat a, b; int ra = stat("/", &a), rb2 = stat("/user", &b);
        wd("stat(\"/\") = %d Gerät %llu Knoten %llu   stat(\"/user\") = %d Gerät %llu Knoten %llu", ra, (unsigned long long)a.st_dev, (unsigned long long)a.st_ino,
           rb2, (unsigned long long)b.st_dev, (unsigned long long)b.st_ino);
    }
    static const char *wege[] = { "/user/data", "/user/home", "/user/app", "/user/av_contents", "/system_data/priv", "/system_data/httpcache", "/data", "/mnt/usb0", NULL };
    for (int i = 0; wege[i]; i++) wd_weg(wege[i]);
    wd("WEG-DIAGNOSE ENDE - bitte die Rückmeldung senden (Knopf \"Rückmeldung\").");
}
#endif
void plattform_start(void)
{
#ifdef WEG_DIAGNOSE
    zugriff_wegdiagnose = wegdiagnose;   /* NEU 1.1.1: nur die Diagnose-Fassung (nur lesen) */
#endif
    zugriff_speicher_knapp = speicher_knapp;   /* NEU 1.0.7: Sicherheitsbremse (alle Fassungen) */
    zugriff_als_besitzer = als_besitzer;       /* NEU 1.0.9: private Ordner von Programmen (alle Fassungen, siehe oben) */
#ifndef KERN_LOESCHEN
    { pthread_t t; if (pthread_create(&t, NULL, speicher_messung, NULL) == 0) pthread_detach(t); }
#endif
    sceSystemServiceHideSplashScreen();
    zugriff_sony_deinstallieren = sony_deinstallieren; zugriff_startordner_entfernen = startordner_weg;
    zugriff_einbindung = einbindung_abfragen;   /* NEU 1.0.7: nur lesen (statfs) - in allen Fassungen */
    zugriff_medium_loeschen = medium_loeschen; zugriff_spielstand_austragen = spielstand_austragen; zugriff_ps4tr_austragen = ps4tr_austragen; zugriff_ps4tr_eintrag = ps4tr_eintrag; zugriff_ps4tr_zaehler = ps4tr_zaehler; zugriff_ps4tr_frei = ps4tr_frei; zugriff_ps4tr_leer = ps4tr_leer; zugriff_pkg_installieren = pkg_installieren; zugriff_kachel_eintragen = kachel_eintragen; kern_konsole_kennung = konsole_kennung;   /* NEU 1.9 (16.12.2026) */ zugriff_sicherung_db = sicherung_db;   /* NEU 1.9: Sichern und Wiederherstellen */ ablauf_wach_halten = wach_halten;   /* NEU 1.9: Konsole während Sichern/Zurückholen wach halten */   /* NEU 1.0.7 (01.11.2026): in allen Fassungen - löschen nur die echte */
    zugriff_diagnose = diagnose_klog;
    zugriff_playden = playden_web;   /* NEU 1.0.10: nur fragen in allen Fassungen - beenden schickt nur die echte (zugriff_datei.c, KERN_LOESCHEN) */
    zugriff_titel_laeuft = titel_laeuft; zugriff_port_belegt = port_belegt;   /* NEU 1.0.10 (Codex-Prüfung 163): nur fragen */
    zugriff_prog_laeuft = prog_laeuft;   /* NEU 1.4: nur lesen */
    zugriff_titel_offen = plattform_titel_offen;   /* NEU 2.0 (28.12.2026): nur lesen */
    kern_konto_kennung = konto_kennung;   /* E-2912-09: nur lesen */
    kern_konto_name = konto_name;   /* NEU 2.0 (Punkt 9 d): nur lesen, nur Anzeige - in allen Fassungen */
    zugriff_quelle_eingebunden = quelle_eingebunden;   /* NEU 1.4 (Rückmeldungen #260/#276): nur lesen (Einhängeliste) */
#ifdef KERN_LOESCHEN
    zugriff_selbst_uebergeben = selbst_uebergeben;   /* nur die echte Fassung - die Simulation übergibt nie */
    kern_ps4_sony_eingetragen = sony_ps4_eingetragen;   /* NEU 1.0.7: PS4-Inventar - Menüeintrag nur abfragen */
    zugriff_system_ex_oeffnen = system_ex_oeffnen;   /* NEU 1.0.7: nur die echte Fassung */
    zugriff_kachel_db = kachel_db;   /* NEU 1.0.10: nur die echte Fassung (eigene SQLite mit Dateizugriff) */
    zugriff_zusatz = zusatz;           /* NEU 1.0.10 (22:40): Zusatzinhalte zuerst über Sony austragen, in addcont.db nachgesehen */
    zugriff_update = update_entfernen; /* NEU 1.1: Update eines installierten Spiels über Sony */
    zugriff_eingetragen = eingetragen_frage;   /* NEU 1.1 (Codex-Prüfung 328): nur lesen */
#endif
}
/* NEU 1.0.6 (da_Chris86 29.10.2026 23:08; seit 1.0.8 in allen Fassungen, auch zum Beenden): Auftrag an den Hintergrundteil von ps5cleanup.elf (127.0.0.1:9099, start/ps5cleanup.c).
 * 1 = Antwort enthält "erwartet", 0 = keine Verbindung, -1 = andere Antwort (Text in t) */
static int hintergrund_fragen(const char *pfad, const char *erwartet, char *t, size_t tl)
{
    t[0] = 0;
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) { snprintf(t, tl, "kein Socket (%s)", strerror(errno)); return 0; }
    struct timeval z = { 3, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &z, sizeof z); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(9099); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(c, (struct sockaddr *)&a, sizeof a)) { snprintf(t, tl, "keine Verbindung zu 127.0.0.1:9099 (%s)", strerror(errno)); close(c); return 0; }
    char anf[400]; snprintf(anf, sizeof anf, "GET %s HTTP/1.0\r\n\r\n", pfad);
    if (send(c, anf, strlen(anf), 0) < 0) { snprintf(t, tl, "Senden fehlgeschlagen (%s)", strerror(errno)); close(c); return 0; }
    char p[1024]; size_t n = 0;
    for (;;) { ssize_t r = recv(c, p + n, sizeof p - 1 - n, 0); if (r <= 0) break; n += (size_t)r; if (n >= sizeof p - 1) break; }
    p[n] = 0; close(c);
    if (strstr(p, erwartet)) { snprintf(t, tl, "%s", erwartet); return 1; }
    const char *k = strstr(p, "\r\n\r\n");
    snprintf(t, tl, "Antwort ohne Bestätigung: %.80s%s%.60s", n ? p : "(leer)", k && k[4] ? " / " : "", k && k[4] ? k + 4 : "");
    for (char *q = t; *q; q++) if (*q == '\r' || *q == '\n') *q = ' ';
    return -1;
}
/* NEU 1.6 (Fundament): was der Startteil (ELF) beim Start an der Konsole verändert hat - Zeilen mit \n, 0 = nichts oder kein Startteil */
/* NEU 1.6 (da_Chris86 06.12.2026 18:47: "wenn der User doch schon die 1.5 runterlädt, dann soll er nach dem Runterladen 1.5 starten und nicht
 * weiterhin 1.4"): die gerade abgelegte, geprüfte neue ELF wie der Payload Manager an den ELF-Loader des Jailbreaks (127.0.0.1:9021) geben.
 * Die neue Fassung bittet beim Start den alten Hintergrundteil, sich zu beenden (start/ps5cleanup.c bitte_beenden). */
bool plattform_elf_starten(const char *daten, size_t n, char *grund, size_t gn)
{
    if (gn) grund[0] = 0;
    if (!daten || n < 1024 || memcmp(daten, "\x7f" "ELF", 4)) { if (gn) snprintf(grund, gn, "keine ELF-Datei"); return false; }
    const char *d = daten;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9021); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    struct timeval zt = { 10, 0 };
    if (s >= 0) setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &zt, sizeof zt);
    if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a) != 0) { int e = errno; if (s >= 0) close(s); if (gn) snprintf(grund, gn, "ELF-Loader (Port 9021) antwortet nicht (%s)", strerror(e)); return false; }
    size_t w = 0; while (w < n) { ssize_t r = send(s, d + w, n - w, 0); if (r <= 0) break; w += (size_t)r; }
    shutdown(s, SHUT_WR); close(s);
    if (w != n) { if (gn) snprintf(grund, gn, "nur %zu von %zu Byte übergeben", w, n); return false; }
    klog_printf("PS5 Cleanup: neue Version an den ELF-Loader gegeben (%zu Byte)\n", n);
    return true;
}
int plattform_startbericht(char *aus, size_t max)
{
    if (!max) return 0;
    aus[0] = 0;
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return 0;
    struct timeval z = { 3, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &z, sizeof z); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(9099); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    static const char ANF[] = "GET /ps5cleanup-startbericht HTTP/1.0\r\n\r\n";
    if (connect(c, (struct sockaddr *)&a, sizeof a) || send(c, ANF, sizeof ANF - 1, 0) < 0) { close(c); return 0; }
    char p[4096]; size_t n = 0;
    for (;;) { ssize_t r = recv(c, p + n, sizeof p - 1 - n, 0); if (r <= 0) break; n += (size_t)r; if (n >= sizeof p - 1) break; }
    p[n] = 0; close(c);
    const char *k = strstr(p, "PS5CLEANUP-STARTBERICHT\n");
    if (!k) return 0;   /* älterer Startteil kennt die Frage nicht */
    k += 24;
    snprintf(aus, max, "%s", k);
    int zeilen = 0; for (const char *q = aus; *q; q++) if (*q == '\n') zeilen++;
    return zeilen;
}
/* NEU 1.0.8 (Arbeitsplan 3.2, PLAN 1.0.8 Punkt 8): sauber beenden. Bis 1.0.7 beendete sich die Oberfläche wie der SDL-Baukasten mit
 * sceSystemServiceLoadExec("exit") - die App wurde vollständig beendet, nur das Starten des Nachfolgers "exit" meldete die PS5 als Fehler
 * ("Exit spawn failed ... ELF path=exit"). Jetzt bittet sie den Hintergrundteil (start/ps5cleanup.c), sie von außen zu beenden
 * (sceSystemServiceKillApp, wie ps5-payload-dev/websrv hbldr.c beim Wechsel der App). Antwortet er nicht (z. B. ein älterer Hintergrundteil
 * oder keiner) oder läuft sie nach 5 s noch: wie bisher LoadExec("exit"). */
static bool hintergrund_beendet_uns(void)
{
    char pfad[64], t[300];
    snprintf(pfad, sizeof pfad, "/ps5cleanup-schliessen?pid=%d", (int)getpid());
    int r = hintergrund_fragen(pfad, "PS5CLEANUP-BEENDE-JETZT", t, sizeof t);
    klog_printf("PS5 Cleanup: Beenden über den Hintergrundteil -> %d %s\n", r, t);
    return r == 1;
}
void plattform_ende(void)
{
    /* NEU 1.0.7: /system_ex zurückstellen, wenn PS5 Cleanup es in dieser Sitzung beschreibbar gemacht hat - außer der
     * Hintergrundteil entfernt gleich noch den Startordner (er stellt danach selbst zurück) */
#ifdef KERN_LOESCHEN   /* nur die echte Fassung verändert etwas (Prüf-/Simulationsfassung: Sony stellt beim Neustart zurück) */
    if (!selbst_uebergeben_ok) { int r = so_zurueck(); klog_printf("PS5 Cleanup: /system_ex zurückstellen am Ende -> %d\n", r); }
#endif
    if (hintergrund_beendet_uns()) {
        for (int i = 0; i < 50; i++) usleep(100000);       /* gleich beendet uns der Hintergrundteil */
        klog_printf("PS5 Cleanup: nach 5 s noch nicht beendet - beende wie bisher\n");
    }
    sceSystemServiceLoadExec("exit", NULL);
}
const char *plattform_name(void) { return "PS5"; }
/* NEU 1.4: die App mit eigener Kachel - Stand beim Hintergrundteil von ps5cleanup.elf (127.0.0.1:9099) erfragen (1.7: "Als App installieren" entfernt)
 * Stand: erste Zeile "PS5CLEANUP-APP da=.. aktuell=.. helfer=.. modus=..
 * auftrag=.. ok=..", danach der Text des letzten Auftrags. -1 = keine Antwort */
int plattform_app_stand(char *aus, size_t n)
{
    char t[1400];
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return -1;
    struct timeval z = { 2, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &z, sizeof z); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(9099); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(c, (struct sockaddr *)&a, sizeof a)) { close(c); return -1; }
    static const char ANF[] = "GET /ps5cleanup-app-status HTTP/1.0\r\n\r\n";
    if (send(c, ANF, sizeof ANF - 1, 0) < 0) { close(c); return -1; }
    size_t k = 0;
    for (;;) { ssize_t r = recv(c, t + k, sizeof t - 1 - k, 0); if (r <= 0) break; k += (size_t)r; if (k >= sizeof t - 1) break; }
    t[k] = 0; close(c);
    const char *b = strstr(t, "PS5CLEANUP-APP ");
    if (!b) return -1;
    snprintf(aus, n, "%s", b);
    return 0;
}


bool plattform_englisch(void)
{
    int v = SPRACHE_DEUTSCH;
    if (sceSystemServiceParamGetInt(SCE_SYSTEM_SERVICE_PARAM_ID_LANG, &v) != 0) return false;
    return v != SPRACHE_DEUTSCH;
}
const char *plattform_sprache_kuerzel(void)   /* NEU 1.4 */
{
    int v = -1;
    if (sceSystemServiceParamGetInt(SCE_SYSTEM_SERVICE_PARAM_ID_LANG, &v) != 0) return "";
    return ps5_sprache_kuerzel(v);
}

static char ort[1024];
const char *plattform_eigener_ort(void)
{
    if (!ort[0] && !getcwd(ort, sizeof ort)) ort[0] = 0;
    if (!strcmp(ort, "/")) ort[0] = 0;                 /* kein eigener Ordner bekannt */
    return ort;
}
int plattform_upd_suchorte(const char **o, int max)   /* NEU 1.3 - siehe plattform.h */
{
    static const char *const usb[] = { "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7" };
    int n = 0;
    /* NEU 1.4-2.0: die App bringt die ELF mit (/data/homebrew/PSCL00001/ps5cleanup_v<x>.elf) und startet sie selbst - "Update holen -
     * Ja, ersetzen" soll diese Datei erneuern, sonst startet die App beim nächsten Mal wieder die alte */
    {   struct stat s; if (n < max && lstat("/data/homebrew/PSCL00001/.ps5cleanup_app", &s) == 0 && S_ISREG(s.st_mode)) o[n++] = "/data/homebrew/PSCL00001"; }
    for (int i = 0; i < 8 && n < max; i++) o[n++] = usb[i];
    if (n < max) o[n++] = "/data";
    const char *e = plattform_eigener_ort();   /* der Laufzeitbereich der eigenen Kachel (/mnt/sandbox/...) ist kein Speicherort */
    if (e && e[0] == '/' && strncmp(e, "/mnt/sandbox", 12) && n < max) o[n++] = e;
    return n;
}

zugriff *plattform_zugriff(void)
{
    datei_optionen o = { .wurzel = "" };
#ifdef KERN_LOESCHEN
    return zugriff_datei(&o);                         /* Release-Bau (bauen.sh Fassung "release"): echtes Löschen */
#else
    return zugriff_sim(zugriff_datei(&o));            /* PS5-Bau ohne KERN_LOESCHEN -> kann gar nicht löschen */
#endif
}

/* wie ps5info.c: Rechte so weit anheben, dass /dev/ddd geöffnet werden darf (nur dieser Prozess) */
static void rechte_anheben(konsole_info *k)
{
    uint8_t caps[16];
    pid_t pid = getpid();
    int r1 = kernel_set_ucred_authid(pid, 0x4800000000000010ULL), r3 = -99;
    int r2 = kernel_get_ucred_caps(pid, caps);
    if (r2 == 0) { caps[7] |= 0x40; r3 = kernel_set_ucred_caps(pid, caps); }
    int r4 = setuid(0), e4 = r4 ? errno : 0;
    /* NEU 1.9 (Prüfung 732 C1.6): läuft PS5 Cleanup ohne Rechte (andere Firmware), sah man bisher nur Folgefehler */
    if (k) snprintf(k->start_diag, sizeof k->start_diag, "%s: authid -> %d, caps -> %d/%d, setuid(0) -> %d (errno %d), uid %d, euid %d",
                    SP_EN ? "Rights at start" : "Rechte beim Start", r1, r2, r3, r4, e4, (int)getuid(), (int)geteuid());
}
static int laufwerk_status(void)
{
    int fd = open("/dev/ddd", O_RDWR);
    if (fd < 0) return -1;
    ddd_abfrage_t a; uint32_t aus = DDD_UNGUELTIG;
    memset(&a, 0, sizeof a);
    a.aus_laenge = (int32_t)sizeof aus; a.aus_puffer = (uint8_t *)&aus;
    int r = ioctl(fd, DDD_STATUS_IOCTL, &a);
    close(fd);
    return ddd_antwort_pruefen(r, a.status, aus);
}

/* NEU 1.5 (da_Chris86 01.12.2026, #316/#318): Sony meldet bei einer Konsole "CFI-ZDD1" - die Nummer des abnehmbaren Laufwerks statt
 * der Konsole (alle drei Meldungen von derselben Konsole; Vermutung da_Chris86: repariert, Nummer falsch eingetragen). Dann:
 * (1) ein zweiter Leseweg über sysctl machdep.icc.hw_model; (2) bleibt es ungültig, nur der Produktcode aus der IDPS (Byte 4-7) -
 * er ist für alle Konsolen eines Typs gleich (keine Kennung dieser einen Konsole) und zeigt, ob es eine Slim oder Pro ist.
 * Bewusst KEIN Lesen des System-Flash (Entscheidung 01.12.2026: für einen Einzelfall kein Zugriff auf diesen Bereich). */
static bool modell_gueltig(const char *m)
{
    return m && !strncmp(m, "CFI-", 4) && m[4] >= '0' && m[4] <= '9' && m[5] >= '0' && m[5] <= '9' && m[6] >= '0' && m[6] <= '9' && m[7] >= '0' && m[7] <= '9';
}
static void modell_zweiter_weg(konsole_info *k)
{
    char m[64] = {0}; size_t l = sizeof m - 1;
    if (sigsetjmp(g_jb, 1) == 0 && sysctlbyname("machdep.icc.hw_model", m, &l, NULL, 0) == 0 && modell_gueltig(m)) {
        snprintf(k->modell_sony, sizeof k->modell_sony, "%s", k->modell); snprintf(k->modell, sizeof k->modell, "%s", m); k->modell_weg = 1; return;
    }
    unsigned char id[16]; size_t il = sizeof id;
    if (sigsetjmp(g_jb, 1) == 0 && sysctlbyname("machdep.idps", id, &il, NULL, 0) == 0 && il >= 8)
        snprintf(k->produkt, sizeof k->produkt, "%02X%02X%02X%02X", id[4], id[5], id[6], id[7]);
}
void plattform_konsole(konsole_info *k)
{
    memset(k, 0, sizeof *k);
    struct sigaction sa, alt1, alt2; memset(&sa, 0, sizeof sa); sa.sa_handler = bei_fehler;
    sigaction(SIGSEGV, &sa, &alt1); sigaction(SIGBUS, &sa, &alt2);
    char m[256] = {0};
    if (sigsetjmp(g_jb, 1) == 0) { if (sceKernelGetHwModelName(m) == 0) snprintf(k->modell, sizeof k->modell, "%s", m); }
    if (!modell_gueltig(k->modell)) modell_zweiter_weg(k);   /* NEU 1.5: z. B. "CFI-ZDD1" (#316, #318) */
    SwVersion v; memset(&v, 0, sizeof v); v.size = sizeof v;
    if (sigsetjmp(g_jb, 1) == 0 && sceKernelGetProsperoSystemSwVersion(&v) == 0 && v.version)
        snprintf(k->firmware, sizeof k->firmware, "%x.%02x", (v.version >> 24) & 0xFF, (v.version >> 16) & 0xFF);
    int st = -1;
    if (sigsetjmp(g_jb, 1) == 0) { rechte_anheben(k); st = laufwerk_status(); }
    {   size_t l = strlen(k->start_diag);   /* NEU 1.9 (Prüfung 732 C1.6): Rohwert der Firmware, Modell und Laufwerk-Abfrage dazu */
        snprintf(k->start_diag + l, sizeof k->start_diag - l, "%sFirmware 0x%08X, %s %s, ddd %d", l ? " · " : "", (unsigned)v.version, SP_EN ? "model" : "Modell", m[0] ? m : "-", st); }
    k->ddd_bekannt = true; k->ddd = st;         /* wie 1.0.5: Antwort da, -1 = nicht auslesbar */
    sigaction(SIGSEGV, &alt1, NULL); sigaction(SIGBUS, &alt2, NULL);
}

/* NEU 1.0.7 (Infoleiste "Speicher frei"): nur lesen (statfs). M.2/USB zählen nur, wenn dort wirklich etwas eingehängt ist -
 * sonst würde statfs den darüberliegenden Speicher melden. */
/* NEU 1.0.7 (da_Chris86 02.11.2026 15:45 / 16:57): Protokoll ohne USB-Stick - eigener Ordner /data/PS5-Cleanup-Protokolle, jeder Lauf
 * eine eigene Datei mit Datum und Uhrzeit (wie auf dem Stick). NICHT im Ordner von PS5 Cleanup - der geht bei der Selbstentfernung weg.
 * Nie angeboten, nie gelöscht (kern_schutz.c, kern_suche.c); der Hintergrundteil hängt bei der Selbstentfernung seine Schlusszeilen
 * an (start/sw_protokoll.c). Nur die echte Fassung legt den Ordner an - einzig dieses mkdir in plattform_ps5.o (app/bauen.sh prüft; die Test-Fassung
 * mit Mitschnitt legt zusätzlich ihren Ordner PS5-Cleanup-Test an, plattform_test_ordner). */
long long plattform_frei_bytes(const char *pfad)
{
    struct statfs s;
    if (!pfad || statfs(pfad, &s) != 0 || s.f_blocks == 0) return -1;
    return (long long)s.f_bavail * (long long)s.f_bsize;
}
#ifdef MITSCHNITT
/* NEU 1.0.8 (Arbeitsplan 2.7): nur die Test-Fassung - Ordner PS5-Cleanup-Test für Mitschnitt und Bildschirmbilder: auf dem USB-Laufwerk,
 * ohne USB-Laufwerk unter /data. Neu angelegt oder schon da und ein echter Ordner (kein Verweis); nie etwas darin gelöscht. */
const char *plattform_test_ordner(void)
{
    static char p[64];
    const char *o = plattform_stick_ordner();
    const char *wo[2] = { o, "/data" };
    for (int i = 0; i < 2; i++) {
        if (!wo[i]) continue;
        snprintf(p, sizeof p, "%s/PS5-Cleanup-Test", wo[i]);
        struct stat st;
        zugriff_wechsel_sperren();   /* NEU 1.0.10: nie mitten in einem Besitzer-Wechsel anlegen */
        bool neu_ok = lstat(p, &st) == 0 || mkdir(p, 0755) == 0 || errno == EEXIST;
        int e = errno;
        zugriff_wechsel_frei();
        if (!neu_ok) { klog_printf("PS5 Cleanup: %s nicht anlegbar: %s\n", p, strerror(e)); continue; }
        if (lstat(p, &st) == 0 && S_ISDIR(st.st_mode)) return p;
    }
    return NULL;
}
#endif
/* da_Chris86 02.11.2026 17:23: USB-Stick -> interne Platte -> M.2 (nur wenn die interne Platte voll oder nicht beschreibbar ist) */
const char *plattform_protokoll_ordner(int nr)
{
    static const char *const O[2] = { "/data/PS5-Cleanup-Logs", "/mnt/ext1/PS5-Cleanup-Logs" };   /* 1.4 (da_Chris86 25.11.2026): einheitlicher Name, bis 1.3 PS5-Cleanup-Protokolle */
    if (nr < 0 || nr > 1) return NULL;
    const char *o = O[nr];
#ifdef KERN_LOESCHEN
    long long frei = -1, ges = 0;
    if (nr == 0) frei = plattform_frei_bytes("/user");                    /* /data liegt auf /user */
    else if (!plattform_speicher(1, &frei, &ges)) { klog_printf("PS5 Cleanup: keine M.2 eingehängt - kein Protokoll-Ordner dort\n"); return NULL; }
    if (frei >= 0 && frei < PLATTFORM_PROT_MIN_FREI) { klog_printf("PS5 Cleanup: %s - zu wenig Platz (%lld Byte)\n", o, frei); return NULL; }
    struct stat st;
    if (lstat(o, &st) != 0) {
        if (mkdir(o, 0755) != 0 && errno != EEXIST) { klog_printf("PS5 Cleanup: Protokoll-Ordner %s nicht anlegbar: %s\n", o, strerror(errno)); return NULL; }
        if (lstat(o, &st) != 0) return NULL;
    }
    if (!S_ISDIR(st.st_mode)) { klog_printf("PS5 Cleanup: %s ist kein Ordner - nicht benutzt\n", o); return NULL; }   /* auch kein Verweis */
#endif
    return o;
}
const char *plattform_stick_ordner(void)
{
    static char o[16];
    for (int i = 0; i < 8; i++) {
        snprintf(o, sizeof o, "/mnt/usb%d", i);
        struct statfs s;
        if (statfs(o, &s) == 0 && !strcmp(s.f_mntonname, o) && s.f_blocks > 0 && !(s.f_flags & MNT_RDONLY)) return o;
    }
    return NULL;
}
const char *plattform_db_ordner(void) { return "/system_data/priv/mms"; }
/* NEU 1.0.7 (PS5-Test 02.11.2026): appinfo.db nur lesen und die Zeilen an den Kern geben (siehe plattform.h) */
typedef struct { kern *k; void (*zeile)(struct kern *k, const char *titel, const char *feld, const char *wert); } appinfo_ctx;
static void appinfo_cb(void *c, const char *titel, const char *feld, const char *wert) { appinfo_ctx *x = c; x->zeile(x->k, titel, feld, wert); }
static void spst_melde(void *x, const char *p, int s, const char *g)
{
    (void)x; char z[700];
    snprintf(z, sizeof z, "%s (nur lesen) - %d Spielstand-Titel%s%s", p, s, g[0] ? " - " : "", g); klog_zeile(z);   /* der Pfad nennt das Konto (29.12.2026, Mitschrift der .44) */
    if ((s < 0 || g[0]) && plattform_meldung) { snprintf(z, sizeof z, SP_EN ? "Sony's save list %s (read only): %d titles%s%s" : "Sonys Spielstand-Liste %s (nur gelesen): %d Titel%s%s", p, s, g[0] ? " – " : "", g); plattform_meldung(z); }   /* Prüfung 732 C1.3 */
}
void plattform_appinfo_lesen(struct kern *k, void (*zeile)(struct kern *k, const char *titel, const char *feld, const char *wert))
{
    const char *q = plattform_db_ordner();
    if (!k || !zeile || !q) return;
    appinfo_ctx c = { k, zeile };
    const char *g = "";
    int r = db_appinfo_angaben(k->a, q, appinfo_cb, &c, &g);
    klog_printf("PS5 Cleanup: appinfo.db (nur lesen) - %d Zeilen mit Zuordnungen/Zusatzinhalt-Angaben%s%s\n", r, g[0] ? " - " : "", g);
    /* NEU 1.0.10 (da_Chris86 10.11.2026): app.db je Titel für die Datenbank-Übersicht im Protokoll - nur lesen */
    g = "";
    int t = db_appdb_titel(k->a, q, appinfo_cb, &c, &g);
    if (t < 0) k->APPDB_FEHLER = true;   /* NEU 1.6 (Codex 611): nur teilweise gelesen - der Abgleich vergleicht die Titel dann nicht */
    klog_printf("PS5 Cleanup: app.db (nur lesen) - %d Titel%s%s\n", t, g[0] ? " - " : "", g);
    /* NEU 2.0 (B5/B10): Sonys Liste der Aufnahmen - Datum, Laenge, Konto und Trophaee je Bild/Video (nur lesen) */
    const char *ga = g; g = "";
    int av = db_aufnahmen_angaben(k->a, q, appinfo_cb, &c, &g);
    klog_printf("PS5 Cleanup: av_content.db (nur lesen) - %d Aufnahmen%s%s\n", av, g[0] ? " - " : "", g);
    g = ga;
    /* NEU 1.9 (Prüfung 732 C1.3, Firmware 14.xx): Zeilenzahl und Fehlergrund von Sonys Listen auch ins Nutzer-Protokoll - auf einer anderen
     * Firmware ist das die erste Stelle, an der sich ein geänderter Aufbau zeigt */
    {   const char *ga = g;   /* g ist hier der Grund von app.db; den von appinfo.db hat klog oben */
        char z[700]; snprintf(z, sizeof z, SP_EN ? "Sony's lists (read only): appinfo.db %d rows · app.db %d titles%s%s" : "Sonys Listen (nur gelesen): appinfo.db %d Zeilen · app.db %d Titel%s%s",
                 r, t, ga[0] ? " – " : "", ga);
        if (plattform_meldung) plattform_meldung(z);
        snprintf(z, sizeof z, SP_EN ? "Sony's capture list (read only): av_content.db %d captures" : "Sonys Liste der Aufnahmen (nur gelesen): av_content.db %d Aufnahmen", av);
        if (plattform_meldung) plattform_meldung(z); }
    /* NEU 1.0.8 (PS5-Test 07.11.2026): Sonys Spielstand-Liste je Benutzer (/system_data/savedata/<Benutzer>/db/user/savedata.db), nur lesen -
     * die Titel der Spielstände nennen meist das Spiel, auch wenn es nicht mehr installiert ist */
    db_spielstand_alle(k->a, "", appinfo_cb, &c, spst_melde, NULL);   /* F-053 (30.12.2026): PS4- und PS5-Spielstände */
}
void plattform_protokoll_zeile(const char *t) { char *ohne = kern_ohne_identitaet(t); klog_printf("PS5 Cleanup Protokoll: %s\n", ohne ? ohne : t ? t : ""); free(ohne); }   /* E-2912-09 */

/* Codex-Prüfung 91: alle USB-Laufwerke zusammen - die Funde auf /mnt/usb1 standen sonst am Balken von /mnt/usb0 */
static int usb_summe(long long *frei, long long *gesamt)
{
    int n = 0; long long f = 0, g = 0;
    for (int i = 0; i < 8; i++) {
        char p[16]; snprintf(p, sizeof p, "/mnt/usb%d", i);
        struct statfs s;
        if (statfs(p, &s) != 0 || strcmp(s.f_mntonname, p) != 0 || s.f_blocks == 0) continue;
        f += (long long)s.f_bavail * (long long)s.f_bsize; g += (long long)s.f_blocks * (long long)s.f_bsize; n++;
    }
    if (n > 0 && frei && gesamt) { *frei = f; *gesamt = g; }
    return n;
}
int plattform_usb_anzahl(void) { return usb_summe(NULL, NULL); }
int plattform_usb_kennung(void)
{
    unsigned h = 0;
    for (int i = 0; i < 8; i++) {
        char p[16]; snprintf(p, sizeof p, "/mnt/usb%d", i);
        struct statfs s;
        if (statfs(p, &s) != 0 || strcmp(s.f_mntonname, p) != 0 || s.f_blocks == 0) continue;
        h = (((h * 31u + (unsigned)i + 1u) * 31u + (unsigned)s.f_blocks) * 31u + (unsigned)((unsigned long long)s.f_blocks >> 32)) * 31u + (unsigned)s.f_bsize;
        h = (h * 31u + (unsigned)s.f_fsid.val[0]) * 31u + (unsigned)s.f_fsid.val[1];   /* Prüfung 777 P3-3 / 778 P3-7: hilft nur, wenn der Kern die Nummer je Laufwerk neu vergibt - an der PS5 nicht belegt, schadet nicht */
        if (!h) h = 1;
    }
    return (int)(h & 0x0fffffff) + (h ? 1 : 0);
}
bool plattform_speicher(int ort, long long *frei, long long *gesamt)
{
    static const char *const PFAD[4] = { "/user", "/mnt/ext1", "/mnt/ext0", "/mnt/usb0" };
    if (ort < 0 || ort > 3) return false;
    if (ort == 3) return usb_summe(frei, gesamt) > 0;
    struct statfs s;
    if (statfs(PFAD[ort], &s) != 0) return false;
    if (ort != 0 && strcmp(s.f_mntonname, PFAD[ort]) != 0) return false;
    if (s.f_blocks == 0) return false;
    *frei = (long long)s.f_bavail * (long long)s.f_bsize;
    *gesamt = (long long)s.f_blocks * (long long)s.f_bsize;
    return true;
}

/* =================================================================== NEU 1.0.9: Update-Hinweis - neueste Version bei GitHub abfragen
 * da_Chris86 08.11.2026 01:16: bei jedem Start. Nur lesen: eine HTTPS-Anfrage an api.github.com, gesendet wird nur die Anfrage selbst
 * (Programmname "PS5-Cleanup/<Version>" und zwei feste Kopfzeilen). Sonys HTTP-Bibliothek wird erst hier geladen (dlopen) und über die
 * Kennungen (NID) ihrer Funktionen gefunden - wie Sonys Löschdienst. Fehlt etwas, gibt es nur keinen Hinweis; der Start bleibt, wie er war.
 * Das Zertifikat von GitHub prüft Sonys Bibliothek selbst; nur wenn die PS5 die Ausstellerstelle nicht kennt, ein zweiter Versuch ohne (unten). Die NIDs sind aus den Funktionsnamen berechnet; das
 * Verfahren ist mit drei Kennungen gegengeprüft, die dieses Programm schon benutzt (sceContentDeleteInitialize zoxb0wEChEM,
 * sceContentDeleteByPath qC3QW+AltHs, sceAppInstUtilAppInstallTitleDir Wudg3Xe3heE). Aufbau der Aufrufe wie Sonys HTTP-Bibliothek auf
 * der PS4 (gleiche Funktionen). */
#include <dlfcn.h>
#include "cJSON.h"
#define UPD_URL "https://api.github.com/repos/xXBneutzerNameXx/PS5-Cleanup/releases/latest"
#define UPD_MAX (512 * 1024)   /* die Antwort zu 1.0.8 hat gut 10 KB */
enum { U_NETINIT, U_POOL, U_POOLWEG, U_SSLINIT, U_SSLENDE, U_HTTPINIT, U_HTTPENDE, U_VORLAGE, U_VORLAGEWEG, U_VERB, U_VERBWEG, U_ANFR,
       U_ANFRWEG, U_KOPF, U_ZAUF, U_ZVERB, U_ZSEND, U_ZEMPF, U_SENDEN, U_STATUS, U_LESEN, U_ANZ };
static const struct { const char *lib, *nid, *name; } UPD_NID[U_ANZ] = {
    { "libSceNet.sprx", "Nlev7Lg8k3A", "sceNetInit" }, { "libSceNet.sprx", "dgJBaeJnGpo", "sceNetPoolCreate" },
    { "libSceNet.sprx", "K7RlrTkI-mw", "sceNetPoolDestroy" },
    { "libSceSsl.sprx", "hdpVEUDFW3s", "sceSslInit" }, { "libSceSsl.sprx", "0K1yQ6Lv-Yc", "sceSslTerm" },
    { "libSceHttp.sprx", "A9cVMUtEp4Y", "sceHttpInit" }, { "libSceHttp.sprx", "Ik-KpLTlf7Q", "sceHttpTerm" },
    { "libSceHttp.sprx", "0gYjPTR-6cY", "sceHttpCreateTemplate" }, { "libSceHttp.sprx", "4I8vEpuEhZ8", "sceHttpDeleteTemplate" },
    { "libSceHttp.sprx", "qgxDBjorUxs", "sceHttpCreateConnectionWithURL" }, { "libSceHttp.sprx", "P6A3ytpsiYc", "sceHttpDeleteConnection" },
    { "libSceHttp.sprx", "Aeu5wVKkF9w", "sceHttpCreateRequestWithURL" }, { "libSceHttp.sprx", "qe7oZ+v4PWA", "sceHttpDeleteRequest" },
    { "libSceHttp.sprx", "EY28T2bkN7k", "sceHttpAddRequestHeader" },
    { "libSceHttp.sprx", "Tc-hAYDKtQc", "sceHttpSetResolveTimeOut" }, { "libSceHttp.sprx", "0S9tTH0uqTU", "sceHttpSetConnectTimeOut" },
    { "libSceHttp.sprx", "xegFfZKBVlw", "sceHttpSetSendTimeOut" }, { "libSceHttp.sprx", "yigr4V0-HTM", "sceHttpSetRecvTimeOut" },
    { "libSceHttp.sprx", "1e2BNwI-XzE", "sceHttpSendRequest" }, { "libSceHttp.sprx", "0a2TBNfE3BU", "sceHttpGetStatusCode" },
    { "libSceHttp.sprx", "P5pdoykPYTk", "sceHttpReadData" } };
/* NEU 1.0.9: Vorlage mit Zeitgrenzen (einmal am Anfang, für den zweiten Versuch eine frische - PS5-Test 08.11.2026 22:54: an der schon
 * benutzten Vorlage lehnte die PS5 das Abschalten ab) */
static int upd_vorlage(void **fn, int http, const char *ua)
{
    int v = ((int (*)(int, const char *, int, int))fn[U_VORLAGE])(http, ua, 2 /* HTTP 1.1 */, 1 /* Proxy wie die PS5 */);
    if (v < 0) return v;
    ((int (*)(int, uint32_t))fn[U_ZAUF])(v, 5u * 1000 * 1000);    /* Mikrosekunden */
    ((int (*)(int, uint32_t))fn[U_ZVERB])(v, 5u * 1000 * 1000);
    ((int (*)(int, uint32_t))fn[U_ZSEND])(v, 5u * 1000 * 1000);
    ((int (*)(int, uint32_t))fn[U_ZEMPF])(v, 8u * 1000 * 1000);
    return v;
}
static volatile unsigned upd_rueckruf_fehler;   /* was Sonys Prüfung am Zertifikat bemängelt hat (nur fürs Protokoll) */
static int upd_rueckruf(int ssl, unsigned int fehler, void *const zert[], int n, void *x)
{
    (void)ssl; (void)zert; (void)n; (void)x;
    upd_rueckruf_fehler = fehler;
    return 0;   /* trotzdem weiter - nur im zweiten Versuch gesetzt, siehe unten */
}
static void *upd_nid(const char *nid)
{
    uint32_t h = 0;
    return kernel_dynlib_handle(-1, "libSceHttp.sprx", &h) ? NULL : (void *)kernel_dynlib_resolve(-1, h, nid);
}
/* NEU 1.1: eine HTTPS-Anfrage (GET oder POST) mit Sonys HTTP-Bibliothek - der Ablauf von 1.0.9 (Update-Hinweis), jetzt auch für die
 * Rückmeldung (POST an die Rückmeldeseite), die Internet-Prüfung und das Herunterladen eines Updates. Kennt die PS5 die Ausstellerstelle
 * eines Zertifikats nicht (0x8095F00C), gibt es wie bisher einen zweiten Versuch ohne die Prüfung (ohne_pruefung = true). Die Antwort
 * steht in *antwort (malloc, mit 0 am Ende), höchstens amax Bytes. kopf: weitere Kopfzeilen als "Name", "Wert", ..., NULL. */
static bool https_anfrage_sony(const char *methode, const char *url, const char *const *kopf, const void *koerper, size_t klen, const char *ua,
                               char **antwort, size_t *alen, size_t amax, int *status, bool *ohne_pruefung, char *grund, size_t gn)
{
    *antwort = NULL; *alen = 0; *status = 0; *ohne_pruefung = false; grund[0] = 0;
    void *fn[U_ANZ];
    (void)dlopen("libSceNet.sprx", RTLD_LAZY); (void)dlopen("libSceSsl.sprx", RTLD_LAZY); (void)dlopen("libSceHttp.sprx", RTLD_LAZY);
    for (int i = 0; i < U_ANZ; i++) {
        uint32_t h = 0;
        fn[i] = kernel_dynlib_handle(-1, UPD_NID[i].lib, &h) ? NULL : (void *)kernel_dynlib_resolve(-1, h, UPD_NID[i].nid);
        if (!fn[i]) { snprintf(grund, gn, "Sonys HTTP-Bibliothek nicht verfügbar (%s)", UPD_NID[i].name); return false; }
    }
    bool post = methode && !strcmp(methode, "POST");
    int pool = -1, ssl = -1, http = -1, vorlage = -1, verb = -1, anfr = -1, r = 0, st = 0;
    bool ok = false;
    char *buf = NULL;
    ((int (*)(void))fn[U_NETINIT])();   /* meldet vielleicht "schon vorbereitet" - das ist kein Fehler */
    pool = ((int (*)(const char *, int, int))fn[U_POOL])("PS5CleanupNetz", 64 * 1024, 0);
    if (pool < 0) { snprintf(grund, gn, "Netz nicht bereit (0x%08X)", (unsigned)pool); goto ende; }
    ssl = ((int (*)(size_t))fn[U_SSLINIT])(256 * 1024);
    if (ssl < 0) { snprintf(grund, gn, "Verschlüsselung nicht bereit (0x%08X)", (unsigned)ssl); goto ende; }
    http = ((int (*)(int, int, size_t))fn[U_HTTPINIT])(pool, ssl, 256 * 1024);
    if (http < 0) { snprintf(grund, gn, "HTTP nicht bereit (0x%08X)", (unsigned)http); goto ende; }
    vorlage = upd_vorlage(fn, http, ua);
    if (vorlage < 0) { snprintf(grund, gn, "HTTP-Vorlage (0x%08X)", (unsigned)vorlage); goto ende; }
    const char *wie = ""; char wie_b[160] = "";
    for (int versuch = 0; ; versuch++) {
        verb = ((int (*)(int, const char *, int))fn[U_VERB])(vorlage, url, 0);
        if (verb < 0) { snprintf(grund, gn, "HTTP-Verbindung (0x%08X)", (unsigned)verb); goto ende; }
        anfr = ((int (*)(int, int, const char *, uint64_t))fn[U_ANFR])(verb, post ? 1 /* POST */ : 0 /* GET */, url, post ? (uint64_t)klen : 0);
        if (anfr < 0) { snprintf(grund, gn, "HTTP-Anfrage (0x%08X)", (unsigned)anfr); goto ende; }
        for (int i = 0; kopf && kopf[i] && kopf[i + 1]; i += 2) ((int (*)(int, const char *, const char *, uint32_t))fn[U_KOPF])(anfr, kopf[i], kopf[i + 1], 0);
        r = ((int (*)(int, const void *, size_t))fn[U_SENDEN])(anfr, post ? koerper : NULL, post ? klen : 0);
        /* NEU 1.0.9 (PS5-Test 08.11.2026: jede Prüfung endete mit 0x8095F00C - die PS5 kennt die Stelle nicht, die GitHubs Zertifikat
         * ausgestellt hat; Entscheidung 22:28 "entscheide du", Weg A): nur bei genau diesem Fehler ein zweiter Versuch ohne die
         * Zertifikatsprüfung (sceHttpsDisableOption, Kennung SERVER_VERIFY). Falscher Rechnername (0x8095F00B), abgelaufen (0x8095F00D)
         * und alles andere bleiben ein Fehler. Der zweite Versuch steht im Protokoll. */
        if (r == (int)0x8095F00C && versuch == 0) {
            /* PS5-Test 08.11.2026 22:54: "Abschalten abgelehnt" an der schon benutzten Vorlage. Jetzt: frische Vorlage, dann der Reihe nach
             * sceHttpsDisableOption, sceHttpsDisableOptionPrivate (wie auf der PS4), zuletzt ein Rückruf, der Sonys Urteil über das
             * Zertifikat überstimmt (sceHttpsSetSslCallback). Jeder Rückgabewert steht im Protokoll. */
            ((int (*)(int))fn[U_ANFRWEG])(anfr); anfr = -1; ((int (*)(int))fn[U_VERBWEG])(verb); verb = -1;
            ((int (*)(int))fn[U_VORLAGEWEG])(vorlage);
            vorlage = upd_vorlage(fn, http, ua);
            if (vorlage < 0) { snprintf(grund, gn, "die PS5 kennt das Zertifikat nicht (0x8095F00C), neue HTTP-Vorlage (0x%08X)", (unsigned)vorlage); goto ende; }
            void *aus = upd_nid("mSQCxzWTwVI"), *ausp = upd_nid("zJYi5br6ZiQ"), *rr = upd_nid("htyBOoWeS58");
            int a1 = aus ? ((int (*)(int, uint32_t))aus)(vorlage, 0x01 /* SERVER_VERIFY */) : -1;
            int a2 = a1 >= 0 ? 0 : ausp ? ((int (*)(int, uint32_t))ausp)(vorlage, 0x01) : -1;
            int a3 = a1 >= 0 || a2 >= 0 ? 0 : rr ? ((int (*)(int, int (*)(int, unsigned int, void *const[], int, void *), void *))rr)(vorlage, upd_rueckruf, NULL) : -1;
            /* Codex-Prüfung 145 (P3): die Rückgabewerte stehen immer im Protokoll, auch wenn danach etwas anderes scheitert */
            snprintf(wie_b, sizeof wie_b, "%s (Abschalten %s0x%08X, privat %s%s0x%08X, Rückruf %s%s0x%08X)",
                     a1 >= 0 ? "Prüfung abgeschaltet" : a2 >= 0 ? "Prüfung abgeschaltet (privat)" : a3 >= 0 ? "Zertifikat per Rückruf angenommen" : "nicht möglich",
                     aus ? "" : "fehlt ", (unsigned)a1, a1 >= 0 ? "nicht nötig " : "", ausp ? "" : "fehlt ", (unsigned)a2,
                     a1 >= 0 || a2 >= 0 ? "nicht nötig " : "", rr ? "" : "fehlt ", (unsigned)a3);
            wie = wie_b;
            if (a1 < 0 && a2 < 0 && a3 < 0) { snprintf(grund, gn, "die PS5 kennt das Zertifikat nicht (0x8095F00C), zweiter Versuch %s", wie); goto ende; }
            *ohne_pruefung = true; continue;
        }
        break;
    }
    if (r < 0) { snprintf(grund, gn, "keine Verbindung (0x%08X)%s%s", (unsigned)r, *ohne_pruefung ? ", auch im zweiten Versuch: " : "", wie); goto ende; }
    r = ((int (*)(int, int *))fn[U_STATUS])(anfr, &st);
    *status = st;
    if (r < 0) { snprintf(grund, gn, "keine Antwort (0x%08X)%s%s", (unsigned)r, *ohne_pruefung ? ", zweiter Versuch: " : "", wie); goto ende; }
    if (!(buf = malloc(amax + 1))) { snprintf(grund, gn, "kein Speicher"); goto ende; }
    size_t len = 0;
    for (;;) {
        int k = ((int (*)(int, void *, size_t))fn[U_LESEN])(anfr, buf + len, amax - len);
        if (k < 0) { snprintf(grund, gn, "Antwort unvollständig (0x%08X)%s%s", (unsigned)k, *ohne_pruefung ? ", zweiter Versuch: " : "", wie); goto ende; }
        if (k == 0) break;
        len += (size_t)k;
        if (len >= amax) { snprintf(grund, gn, "Antwort zu groß%s%s", *ohne_pruefung ? ", zweiter Versuch: " : "", wie); goto ende; }
    }
    buf[len] = 0;
    *antwort = buf; *alen = len; buf = NULL; ok = true;
    if (*ohne_pruefung) snprintf(grund, gn, "zweiter Versuch ohne Zertifikatsprüfung - die PS5 kennt das Zertifikat nicht; %s%s", wie,
                                 upd_rueckruf_fehler ? " - Sony bemängelte beim Rückruf etwas" : "");   /* bei Erfolg: Hinweis fürs Protokoll */
ende:
    if (anfr >= 0) ((int (*)(int))fn[U_ANFRWEG])(anfr);
    if (verb >= 0) ((int (*)(int))fn[U_VERBWEG])(verb);
    if (vorlage >= 0) ((int (*)(int))fn[U_VORLAGEWEG])(vorlage);
    if (http >= 0) ((int (*)(int))fn[U_HTTPENDE])(http);
    if (ssl >= 0) ((int (*)(int))fn[U_SSLENDE])(ssl);
    if (pool >= 0) ((int (*)(int))fn[U_POOLWEG])(pool);
    free(buf);
    return ok;
}
/* NEU 1.1 (Weg D, da_Chris86 15.11.2026): zuerst die eigene GEPRÜFTE Verbindung (netz_tls.c: mbedTLS 3.6 + Mozilla-Zertifikatsliste,
 * nur in release und testlauf). Kommt darüber keine Antwort, wie bisher Sonys Bibliothek (mit deren zweitem Versuch ohne Prüfung - ein
 * Update lädt plattform_holen darüber nie). grund nennt dann beide Wege fürs Protokoll. */
#ifdef MIT_NETZ_TLS
#include "netz_tls.h"
#endif
static bool https_anfrage(const char *methode, const char *url, const char *const *kopf, const void *koerper, size_t klen, const char *ua,
                          char **antwort, size_t *alen, size_t amax, int *status, bool *ohne_pruefung, char *grund, size_t gn)
{
#ifdef MIT_NETZ_TLS
    char cg[300] = "", sg[400] = "";
    *ohne_pruefung = false; grund[0] = 0;
    if (netz_tls_anfrage(methode, url, kopf, koerper, klen, ua, antwort, alen, amax, status, cg, sizeof cg)) {
        /* fürs Protokoll (PS5-Test): welcher Weg geklappt hat - nur Rechnername, keine Pfade */
        char z[200]; const char *h = strstr(url, "://"); h = h ? h + 3 : url; size_t hl = strcspn(h, "/?#");
        snprintf(z, sizeof z, SP_EN ? "Connection to %.*s: own verified connection, response %d" : "Verbindung zu %.*s: eigene geprüfte Verbindung, Antwort %d",
                 (int)(hl < 80 ? hl : 80), h, *status);   /* NEU 1.2 (Rückmeldung #10, englische Oberfläche): in der Sprache der Oberfläche */
        if (plattform_meldung) plattform_meldung(z); else klog_printf("PS5 Cleanup: %s\n", z);
        return true;
    }
    bool ok = https_anfrage_sony(methode, url, kopf, koerper, klen, ua, antwort, alen, amax, status, ohne_pruefung, sg, sizeof sg);
    snprintf(grund, gn, SP_EN ? "own connection: %s; via Sony: %s" : "eigene Verbindung: %s; über Sony: %s", cg, sg[0] ? sg : (SP_EN ? "got a response" : "Antwort bekommen"));
    return ok;
#else
    return https_anfrage_sony(methode, url, kopf, koerper, klen, ua, antwort, alen, amax, status, ohne_pruefung, grund, gn);
#endif
}
void plattform_name_merken(const char *url)
{
#ifdef MIT_NETZ_TLS
    netz_tls_name_merken(url);
#else
    (void)url;
#endif
}
static char upd_text[65536];   /* 1.7 (Prüfung 642): 64 KB statt 8 KB - der deutsche Teil der Notes steht hinten; NEU 1.3: Release-Notes der letzten Antwort (nur der Faden der Update-Prüfung schreibt und liest) */
void plattform_neueste_text(char *aus, size_t n) { if (n) snprintf(aus, n, "%s", upd_text); }
bool plattform_neueste_version(const char *eigene, char *tag, size_t n, char *grund, size_t gn)
{
    tag[0] = 0; grund[0] = 0;
    upd_text[0] = 0;
    char ua[64]; snprintf(ua, sizeof ua, "PS5-Cleanup/%s", eigene && eigene[0] ? eigene : "?");
    static const char *const kopf[] = { "Accept", "application/vnd.github+json", "X-GitHub-Api-Version", "2022-11-28", NULL };
    char *buf = NULL, g[400] = ""; size_t len = 0; int st = 0; bool ohne = false;
    if (!https_anfrage("GET", UPD_URL, kopf, NULL, 0, ua, &buf, &len, UPD_MAX, &st, &ohne, g, sizeof g)) { snprintf(grund, gn, "GitHub: %s", g); return false; }
    bool ok = false;
    if (st != 200) snprintf(grund, gn, "GitHub antwortet mit %d%s%s", st, ohne ? " - " : "", ohne ? g : "");
    else {
        cJSON *j = cJSON_ParseWithLength(buf, len);
        const cJSON *t = j ? cJSON_GetObjectItemCaseSensitive(j, "tag_name") : NULL;
        if (cJSON_IsString(t) && t->valuestring && t->valuestring[0]) { snprintf(tag, n, "%s", t->valuestring); ok = true; if (ohne) snprintf(grund, gn, "%s", g); }
        if (ok) {   /* NEU 1.3: die Release-Notes merken - gekürzt nur an einer Zeichengrenze */
            const cJSON *b = cJSON_GetObjectItemCaseSensitive(j, "body");
            if (cJSON_IsString(b) && b->valuestring) {
                size_t l = strlen(b->valuestring);
                if (l >= sizeof upd_text) { l = sizeof upd_text - 1; while (l && ((unsigned char)b->valuestring[l] & 0xC0) == 0x80) l--; }
                memcpy(upd_text, b->valuestring, l); upd_text[l] = 0;
            }
        }
        else snprintf(grund, gn, "keine Versionsangabe in der Antwort%s%s", ohne ? " - " : "", ohne ? g : "");
        cJSON_Delete(j);
    }
    free(buf);
    return ok;
}
/* NEU 1.1: Rückmeldung direkt senden (POST, Formular-Daten) - true, wenn die Rückmeldeseite mit 200 antwortet */
int plattform_rm_nummer = 0;
bool plattform_senden(const char *url, const char *eigene, const char *koerper, size_t len, char *grund, size_t gn)
{
    grund[0] = 0;
    char ua[64]; snprintf(ua, sizeof ua, "PS5-Cleanup/%s", eigene && eigene[0] ? eigene : "?");
    static const char *const kopf[] = { "Content-Type", "application/x-www-form-urlencoded", "Accept", "text/plain", NULL };
    char *buf = NULL, g[400] = ""; size_t alen = 0; int st = 0; bool ohne = false;
    if (!https_anfrage("POST", url, kopf, koerper, len, ua, &buf, &alen, 16 * 1024, &st, &ohne, g, sizeof g)) { snprintf(grund, gn, "%s", g); return false; }
    bool ok = st == 200;
    if (!ok) snprintf(grund, gn, "Rückmeldeseite antwortet mit %d: %.120s", st, buf ? buf : "");
    else if (ohne) snprintf(grund, gn, "%s", g);
    /* NEU 1.5 (Punkt 20): die Rückmeldeseite antwortet {"ok":true,"id":123} - die Nummer merken, damit die PS5 sie zeigen kann */
    plattform_rm_nummer = 0;
    if (ok && buf) { const char *q = strstr(buf, "\"id\":"); if (q) { int n = atoi(q + 5); if (n > 0 && n < 100000000) plattform_rm_nummer = n; } }
    free(buf);
    return ok;
}
/* NEU 1.1: Internet-Prüfung - irgendeine Antwort der Gegenstelle reicht */
bool plattform_erreichbar(const char *url, const char *eigene, char *grund, size_t gn)
{
    char ua[64]; snprintf(ua, sizeof ua, "PS5-Cleanup/%s", eigene && eigene[0] ? eigene : "?");
    static const char *const kopf[] = { "Accept", "text/plain", NULL };
    char *buf = NULL; size_t alen = 0; int st = 0; bool ohne = false;
    bool ok = https_anfrage("GET", url, kopf, NULL, 0, ua, &buf, &alen, 4096, &st, &ohne, grund, gn);
    free(buf);
    return ok && st > 0;
}
/* NEU 1.1 (Freigabe da_Chris86 15.11.2026: "Update holen" - Ja = laden, prüfen, dann die alte löschen; Nein = zusätzlich ablegen) */
/* NEU 1.1: liegt unter pfad genau diese Datei (gleiche Größe, gleicher Inhalt)? */
static bool gleiche_datei(const char *pfad, const char *daten, size_t len)
{
    struct stat st;
    if (lstat(pfad, &st) != 0 || !S_ISREG(st.st_mode) || (size_t)st.st_size != len) return false;
    int fd = open(pfad, O_RDONLY | O_NOFOLLOW); if (fd < 0) return false;
    char b[64 * 1024]; size_t o = 0; bool gleich = true;
    while (gleich && o < len) { ssize_t k = read(fd, b, sizeof b); if (k <= 0 || (size_t)k > len - o || memcmp(b, daten + o, (size_t)k)) gleich = false; else o += (size_t)k; }
    close(fd);
    return gleich && o == len;
}
/* NEU 1.5 (Arbeitsplan Punkt 7) - siehe plattform.h */
int plattform_app_alte_elf_weg(const char *pfad)
{
#ifdef KERN_LOESCHEN
    static const char ORD[] = "/data/homebrew/PSCL00001/";
    const size_t ol = sizeof ORD - 1;
    if (!pfad || strncmp(pfad, ORD, ol)) return EINVAL;
    const char *n = pfad + ol; size_t l = strlen(n);
    if (strchr(n, '/') || l < 14 || strncasecmp(n, "ps5cleanup", 10) || strcasecmp(n + l - 4, ".elf")) return EINVAL;
    struct stat s;
    if (lstat("/data/homebrew/PSCL00001/.ps5cleanup_app", &s) || !S_ISREG(s.st_mode)) return EPERM;   /* nur im eigenen App-Ordner */
    if (lstat("/data/homebrew", &s) || !S_ISDIR(s.st_mode) || lstat("/data/homebrew/PSCL00001", &s) || !S_ISDIR(s.st_mode)) return EPERM;   /* Codex 589: keine Verknüpfung */
    if (lstat(pfad, &s)) return errno;
    if (!S_ISREG(s.st_mode)) return EINVAL;
    return unlink(pfad) == 0 ? 0 : errno;
#else
    (void)pfad; return EPERM;
#endif
}
bool plattform_update_ablegen(const char *ordner, const char *name, const char *daten, size_t len, const char *alt, bool ersetzen,
                             char *ziel, size_t zn, bool *schon_da, bool *alt_geloescht, char *grund, size_t gn)
{
    grund[0] = 0; *schon_da = false; *alt_geloescht = false; snprintf(ziel, zn, "%s/%s", ordner, name);
#ifdef KERN_LOESCHEN
    /* Codex-Prüfung 339: die Zwischendatei wird neu angelegt (O_EXCL) - eine vorhandene gleichnamige Datei oder ein Hardlink darauf wird nie
     * abgeschnitten; vorhandene Dateien werden nie überschrieben, außer der alten Version selbst bei "ersetzen" */
    /* Nachtprüfung 16.11.2026 (Codex-Prüfung 340): eigene Zwischendatei mit eindeutigem Namen (eine fremde gleichnamige Datei wird nie
     * gelöscht); der Zielname wird vor dem Umbenennen mit O_EXCL belegt (nichts Fremdes wird ersetzt); lässt sich die alte Version bei
     * "ersetzen" nicht löschen, ist das kein Erfolg */
    char tmp[1024], neu[1024];
    if (strchr(name, '/') || !strcmp(name, "..") || !strcmp(name, ".") || !name[0]) { snprintf(grund, gn, "ungültiger Dateiname"); return false; }
    if (snprintf(neu, sizeof neu, "%s/%s", ordner, name) >= (int)sizeof neu) { snprintf(grund, gn, "Pfad zu lang"); return false; }
    {   /* NEU 1.1 (PS5-Test 15.11.2026): dieselbe Datei liegt schon da - nicht noch eine Kopie */
        const char *punkt = strrchr(name, '.'); size_t bl = punkt ? (size_t)(punkt - name) : strlen(name);
        char p2[1024];
        for (int i = 1; i <= 9; i++) {
            if (i == 1) snprintf(p2, sizeof p2, "%s", neu);
            else if (snprintf(p2, sizeof p2, "%s/%.*s_%d%s", ordner, (int)bl, name, i, punkt ? punkt : "") >= (int)sizeof p2) break;
            if (!gleiche_datei(p2, daten, len)) continue;
            *schon_da = true; snprintf(ziel, zn, "%s", p2);
            if (ersetzen && alt && alt[0] && strcmp(alt, p2)) {
                if (unlink(alt) != 0) { snprintf(grund, gn, "die neue Version liegt schon als %s da, aber die alte ließ sich nicht löschen", p2); return false; }
                *alt_geloescht = true;
            }
            return true;
        }
    }
    int fd = -1;
    for (int i = 0; i < 20 && fd < 0; i++) {
        if (snprintf(tmp, sizeof tmp, "%s/.ps5cleanup_update_%d_%d.tmp", ordner, (int)getpid(), i) >= (int)sizeof tmp) { snprintf(grund, gn, "Pfad zu lang"); return false; }
        fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0777);
        if (fd < 0 && errno != EEXIST) break;
    }
    if (fd < 0) { snprintf(grund, gn, "Schreiben ging nicht (%s)", ordner); return false; }
    size_t w = 0; while (w < len) { ssize_t k = write(fd, daten + w, len - w); if (k <= 0) break; w += (size_t)k; }
    bool ok = w == len && fsync(fd) == 0; ok = close(fd) == 0 && ok;
    if (!ok) { unlink(tmp); snprintf(grund, gn, "Schreiben ging nicht (%s)", ordner); return false; }
    /* Ziel: bei "ersetzen" der Name der neuen Version, wenn er frei ist oder die alte Version selbst ist; sonst ein freier Name daneben.
     * Ein freier Name wird mit O_EXCL belegt - legt in diesem Moment jemand anders eine Datei an, wird der nächste Name genommen */
    bool alt_selbst = ersetzen && alt && alt[0] && !strcmp(alt, neu);
    if (!alt_selbst) {
        const char *punkt = strrchr(name, '.'); size_t bl = punkt ? (size_t)(punkt - name) : strlen(name);
        bool frei = false;
        for (int i = 1; i <= 9 && !frei; i++) {
            if (i > 1 && snprintf(neu, sizeof neu, "%s/%.*s_%d%s", ordner, (int)bl, name, i, punkt ? punkt : "") >= (int)sizeof neu) break;
            int r = open(neu, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0777);
            if (r >= 0) { close(r); frei = true; }
            else if (errno != EEXIST) break;
        }
        if (!frei) { unlink(tmp); snprintf(grund, gn, "kein freier Dateiname - die alte Version bleibt"); return false; }
    }
    if (rename(tmp, neu) != 0) { unlink(tmp); if (!alt_selbst) unlink(neu); snprintf(grund, gn, "Ablegen ging nicht - die alte Version bleibt"); return false; }   /* neu ist dann nur unser leerer Platzhalter */
    snprintf(ziel, zn, "%s", neu);
    if (ersetzen && alt && alt[0] && strcmp(alt, neu)) {
        if (unlink(alt) != 0) { snprintf(grund, gn, "die neue Version liegt als %s da, aber die alte ließ sich nicht löschen", neu); return false; }
        *alt_geloescht = true;
    }
    return true;
#else
    (void)daten; (void)len; (void)alt; (void)ersetzen;
    snprintf(grund, gn, "Testfassung: nur geladen und geprüft, nichts geschrieben");
    return true;
#endif
}
/* NEU 1.1: Datei herunterladen (GET) - in *daten (malloc), höchstens max Bytes; true nur bei Antwort 200 */
bool plattform_holen(const char *url, const char *eigene, const char *accept, char **daten, size_t *len, size_t max, char *grund, size_t gn)
{
    grund[0] = 0; *daten = NULL; *len = 0;
    char ua[64]; snprintf(ua, sizeof ua, "PS5-Cleanup/%s", eigene && eigene[0] ? eigene : "?");
    const char *kopf[] = { "Accept", accept && accept[0] ? accept : "*/*", NULL };
    char *buf = NULL, g[400] = ""; size_t alen = 0; int st = 0; bool ohne = false;
    if (!https_anfrage("GET", url, kopf, NULL, 0, ua, &buf, &alen, max, &st, &ohne, g, sizeof g)) { snprintf(grund, gn, "%s", g); return false; }
    if (st != 200) { snprintf(grund, gn, "Antwort %d", st); free(buf); return false; }
    /* Codex-Prüfung 339 (P1): ein Update ist ausführbarer Code - nur über eine geprüfte Verbindung. Konnte die PS5 das Zertifikat nicht
     * prüfen (0x8095F00C, zweiter Versuch ohne Prüfung), wird nichts übernommen. */
    if (ohne) { free(buf); snprintf(grund, gn, "die PS5 konnte das Zertifikat nicht prüfen - ohne geprüfte Verbindung wird kein Update geladen"); return false; }
    *daten = buf; *len = alen;
    return true;
}

/* NEU 1.0.10 (da_Chris86 14.11.2026 08:25): laufende Programme (nur lesen) - je Zeile Nummer, Eltern, Benutzer, Name und
 * Pfad der Programmdatei. Grundlage für das Schließen fremder Programme vor dem Löschen. */
#include <sys/user.h>
#include <stddef.h>
/* NEU 1.0.10: Anschlüsse (TCP, IPv4), die ein Programm offen hat - über die Liste seiner offenen Dateien. Rückgabe: Anzahl, -1 = die
 * PS5 gibt die Liste nicht her */
static int prog_ports(int pid, int *ports, int max)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_FILEDESC, pid };
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0) return -1;
    if (n == 0) return 0;
    n += n / 2 + 4096;
    unsigned char *b = malloc(n);
    if (!b) return -1;
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { free(b); return -1; }
    int anz = 0;
    const size_t mind = offsetof(struct kinfo_file, kf_sa_local) + sizeof(struct sockaddr_in);
    for (size_t q = 0; q + 2 * sizeof(int) <= n; ) {
        struct kinfo_file *kf = (struct kinfo_file *)(b + q);
        if (kf->kf_structsize <= 0 || q + (size_t)kf->kf_structsize > n) break;
        q += (size_t)kf->kf_structsize;
        if ((size_t)kf->kf_structsize < mind || kf->kf_type != KF_TYPE_SOCKET || kf->kf_sock_domain != AF_INET || kf->kf_sock_type != SOCK_STREAM) continue;
        struct sockaddr_in sa; memcpy(&sa, &kf->kf_sa_local, sizeof sa);
        int p = (int)ntohs(sa.sin_port);
        if (p <= 0) continue;
        if (anz >= max) { free(b); return -1; }   /* Codex-Prüfung 243: mehr als erwartet - gilt als nicht abfragbar, nie als vollständig */
        ports[anz++] = p;
    }
    free(b);
    return anz;
}
static const char *prog_ports_text(int pid, char *t, size_t tl)
{
    int p[32], n = prog_ports(pid, p, 32); size_t g = 0;
    if (n < 0) { snprintf(t, tl, "Anschlüsse nicht abfragbar"); return t; }
    if (n == 0) { snprintf(t, tl, "-"); return t; }
    t[0] = 0;
    for (int i = 0; i < n; i++) { int w = snprintf(t + g, tl - g, "%s%d", i ? "," : "Anschlüsse ", p[i]); if (w < 0 || (size_t)w >= tl - g) break; g += (size_t)w; }
    return t;
}
int plattform_prozessliste(char *aus, size_t max)
{
    if (!aus || max < 2) return -1;
    aus[0] = 0;
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || n == 0) return -1;
    n += n / 4 + 4096;
    unsigned char *b = malloc(n);
    if (!b) return -1;
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { free(b); return -1; }
    int anz = 0; size_t g = 0;
    for (size_t p = 0; p + sizeof(struct kinfo_proc) <= n; ) {
        struct kinfo_proc *ki = (struct kinfo_proc *)(b + p);
        if (ki->ki_structsize <= 0 || p + (size_t)ki->ki_structsize > n) break;
        p += (size_t)ki->ki_structsize;
        /* NEU 1.6 (07.12.2026): kein kern.proc.pathname mehr - das Ergebnis wurde nie benutzt (pfad dient nur als Puffer für die
         * Anschlüsse), auf FW 12 schrieb jede Abfrage aber 4 Zeilen "not approved" ins Kernel-Protokoll */
        char pfad[512] = "";
        char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
        int w = snprintf(aus + g, max - g, "%d %d %d %s %s\n", (int)ki->ki_pid, (int)ki->ki_ppid, (int)ki->ki_uid, nm, ki->ki_ppid == 0 ? "-" : prog_ports_text((int)ki->ki_pid, pfad, sizeof pfad));
        if (w < 0 || (size_t)w >= max - g) { aus[g] = 0; free(b); return -2 - anz; }   /* Codex-Prüfung 235: Platz reicht nicht - gekürzt, Rückgabe -2 - Anzahl */
        g += (size_t)w; anz++;
    }
    free(b);
    return anz;
}

/* NEU 1.0.10 (da_Chris86 14.11.2026 08:25): fremde Hintergrund-Programme beenden. Aufbau der Programme (PS5-Test 14.11.2026 08:48, FW 12.00):
 * Kern-Fäden haben die Eltern-Nummer 0; Sonys Dienste und Apps sind Kinder von SceSysCore.elf oder heißen Sce...; nachgeladene Programme
 * hängen an Nummer 1 (nanodns.elf, klogsrv.elf, ftpsrv.elf, pldmgr.elf) oder am Lader (elfldr.elf -> kstuff.elf, payload.elf). */
typedef struct { int pid, ppid; long start; char name[24]; } prog;
#define PROG_MAX 1024
/* NEU 1.9 (Prüfung 732 C2, Firmware 14.xx): warum die Programmliste nicht lesbar war - einmal je Sitzung ins Protokoll (bisher nur "nicht feststellbar") */
static void prog_fehler(const char *was, int e, size_t n, int anz)
{
    static bool gemeldet = false; if (gemeldet || !plattform_meldung) return; gemeldet = true;
    char z[300]; snprintf(z, sizeof z, SP_EN ? "Process list not readable: %s (errno %d %s), %zu bytes, %d entries" : "Programmliste nicht lesbar: %s (errno %d %s), %zu Byte, %d Einträge",
                          was, e, e ? strerror(e) : "-", n, anz);
    plattform_meldung(z);
}
static int prog_liste(prog *p, int max)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || n == 0) { prog_fehler("sysctl kern.proc (Größe/size)", errno, n, 0); return -1; }
    n += n / 4 + 4096;
    unsigned char *b = malloc(n);
    if (!b) { prog_fehler("malloc", 0, n, 0); return -1; }
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { prog_fehler("sysctl kern.proc", errno, n, 0); free(b); return -1; }
    int anz = 0;
    for (size_t q = 0; q + sizeof(struct kinfo_proc) <= n; ) {
        struct kinfo_proc *ki = (struct kinfo_proc *)(b + q);
        if (ki->ki_structsize <= 0 || q + (size_t)ki->ki_structsize > n) { if (anz == 0) prog_fehler("Eintragsgröße/entry size", 0, n, ki->ki_structsize); break; }
        q += (size_t)ki->ki_structsize;
        if (anz >= max) { prog_fehler("mehr als erwartet/more than expected", 0, n, anz); free(b); return -1; }               /* mehr als erwartet: lieber nichts anfassen */
        p[anz].pid = (int)ki->ki_pid; p[anz].ppid = (int)ki->ki_ppid; p[anz].start = (long)ki->ki_start.tv_sec;
        size_t l = sizeof ki->ki_comm < sizeof p[anz].name - 1 ? sizeof ki->ki_comm : sizeof p[anz].name - 1;
        memcpy(p[anz].name, ki->ki_comm, l); p[anz].name[l] = 0;
        anz++;
    }
    free(b);
    return anz;
}
/* bleibt immer laufen: der Jailbreak selbst, nanoDNS (hält Sonys Server fern), Payload Manager und FTP-Server (da_Chris86 14.11.2026 09:32:
 * die braucht man nach dem Löschen sofort wieder), ShadowMount (wird nur über seinen eigenen Ablauf angehalten)
 * und PS5 Cleanup */
/* NEU 1.1 (Schritt 4): EINE Liste (seit 1.2 gibt es nur noch den Weg "alle fremden Programme schließen"). Bis 1.0.10 hatte das
 * Beenden je Kachel eine eigene Liste ohne nanoDNS - gegen die Regel "nanoDNS wird nie beendet" (da_Chris86). */
/* NEU 1.3 (Rückmeldung #50): onionHEN wie etaHEN - seine Programme laufen als onion_daemon.elf, onion_util.elf, onion_elfldr.elf (Lader auf 9020),
 * der Entpacker als OnionHEN.elf (aydencharles/onionHEN docs/arch.md); kstuff.elf steht schon in der Liste */
/* NEU 1.8: nexHEN ("nexHEN Daemon") und HyperHEN (hyperhen_daemon.elf ...) wie etaHEN - Belege kern/kern_art.c LAUFEN_WEITER */
static const char *const PROG_IMMER[] = { "elfldr", "kstuff", "etahen", "onion", "nexhen", "hyperhen", "byepervisor", "nanodns", "shadowmount", "ps4mount", "playden", "ps5cleanup", NULL };   /* nie */
/* NEU 1.8 (Testkonsole 13.12.2026: PS5 Cleanup beendete beim Löschen klogsrv - genau dann brach jede Mitschrift des Kernel-Logs ab;
 * da_Chris86 01:15 "Ja, soll weiterlaufen"): klogsrv wie Payload Manager und FTP-Server - ein Werkzeug, das nichts anlegt */
static const char *const PROG_NUR_GEWAEHLT[] = { "pldmgr", "ftpsrv", "zftpd", "klogsrv", NULL };   /* nur wenn genau sie gelöscht werden */
static bool prog_in(const char *n, const char *const *v) { for (int i = 0; v[i]; i++) if (!strncasecmp(n, v[i], strlen(v[i]))) return true; return false; }
static bool prog_behalten(const char *n) { return prog_in(n, PROG_IMMER) || prog_in(n, PROG_NUR_GEWAEHLT); }
/* NEU 1.0.10 (da_Chris86 14.11.2026 12:18)): der Payload Manager und zftpd werden nur beendet, wenn genau sie zum Löschen gewählt sind (kern_laufende_gewaehlt) */
/* NEU 1.1 (da_Chris86 15.11.2026 07:11): für alle Programme, die sonst weiterlaufen (kern_laufende_gewaehlt) - nie ShadowMount, ps4mount, Playden
 * (eigener Ablauf zum Anhalten) und nie PS5 Cleanup; die stehen nie in der Liste */
static char prog_auch_liste[160];
void plattform_schliessen_auch(const char *liste) { snprintf(prog_auch_liste, sizeof prog_auch_liste, "%s", liste ? liste : ""); }
static bool prog_auch(const char *n)
{
    for (const char *z = prog_auch_liste; *z; ) {
        const char *e = strchr(z, ','); size_t l = e ? (size_t)(e - z) : strlen(z);
        const char *zz = z; if (l == 8 && !strncasecmp(z, "onionhen", 8)) { zz = "onion"; l = 5; }   /* NEU 1.3: Datenordner OnionHEN, Programme onion_... */
        if (l > 0 && !strncasecmp(n, zz, l) && strncasecmp(n, "ps5cleanup", 10) && strncasecmp(n, "shadowmount", 11) && strncasecmp(n, "ps4mount", 8) && strncasecmp(n, "playden", 7)) return true;
        if (!e) break;
        z = e + 1;
    }
    return false;
}
static const prog *prog_von(const prog *p, int n, int pid) { for (int i = 0; i < n; i++) if (p[i].pid == pid) return &p[i]; return NULL; }
/* nachgeladen (nicht von Sony): hängt an Nummer 1, ist der Lader selbst oder stammt von einem nachgeladenen Programm ab */
static bool prog_fremd(const prog *p, int n, const prog *x, int syscore, int tiefe)
{
    if (!x || tiefe > 16 || x->pid <= 1 || x->ppid == 0 || x->ppid == syscore || !strncmp(x->name, "Sce", 3)) return false;
    if (x->ppid == 1 || prog_behalten(x->name)) return true;
    return prog_fremd(p, n, prog_von(p, n, x->ppid), syscore, tiefe + 1);
}
/* NEU 1.1 (Schritt 4): was beide Wege zuerst brauchen - die Programmliste, SceSysCore, die eigene Nummer und (auf Wunsch) die Nummer des
 * eigenen Hintergrundteils. Der heißt wie jedes namenlose nachgeladene Programm "payload.elf" und bestätigt seine Nummer selbst; meldet
 * sich keiner, bleibt hg 0 - dann wird kein payload.elf angefasst. */
typedef struct { prog *p; int n, syscore, eig, hg; } prog_lage;
static int prog_hg_suchen(const prog *p, int n, int syscore)
{
    for (int i = 0; i < n; i++) {
        /* NEU 1.6: der Startteil heißt ab 1.6 "ps5cleanup.elf" (start/ps5cleanup.c SYS_thr_set_name), ältere Fassungen "payload.elf" */
        if ((strcmp(p[i].name, "payload.elf") && strcmp(p[i].name, "ps5cleanup.elf")) || !prog_fremd(p, n, &p[i], syscore, 0)) continue;
        char pf[64], t[300]; snprintf(pf, sizeof pf, "/ps5cleanup-ichbin?pid=%d", p[i].pid);
        if (hintergrund_fragen(pf, "PS5CLEANUP-ICH-BIN-ES", t, sizeof t) == 1) return p[i].pid;
    }
    return 0;
}
static bool prog_lage_lesen(prog_lage *l, bool mit_hg)
{
    memset(l, 0, sizeof *l);
    l->p = malloc(sizeof(prog) * PROG_MAX);
    if (!l->p) return false;
    l->n = prog_liste(l->p, PROG_MAX); l->eig = (int)getpid();
    for (int i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, "SceSysCore.elf")) l->syscore = l->p[i].pid;
    if (l->n <= 0 || !l->syscore) return false;
    if (mit_hg) l->hg = prog_hg_suchen(l->p, l->n, l->syscore);
    return true;
}
/* ein Programm ohne Namen, das erst kurz läuft, wird nie beendet (ShadowMount heißt beim Start kurz "payload.elf", Codex-Prüfung 237/238).
 * jetzt_s: der Stichtag - Codex-Prüfung 305: beim Beenden je Kachel EIN Stichtag für den ganzen Durchlauf (wie bis 1.0.10), sonst
 * würde ein Kandidat während des Durchlaufs "alt genug" */
static bool prog_kurz(const prog *x, long jetzt_s) { return x->start <= 0 || jetzt_s - x->start < 92; }
/* NEU 1.4 (zugriff.h zugriff_prog_laeuft): läuft ein nachgeladenes Programm, dessen Name so beginnt? Ein namenloses payload.elf, das erst
 * kurz läuft, könnte es sein (ShadowMount heißt beim Start kurz so) - dann "nicht feststellbar". Nur lesen. */
static int prog_laeuft(const char *name)
{
    prog_lage lg;
    if (!prog_lage_lesen(&lg, false)) { free(lg.p); return -1; }
    int r = 0; long jetzt_s = (long)time(NULL);
    for (int i = 0; i < lg.n && r != 1; i++) {
        const prog *x = &lg.p[i];
        if (x->pid == lg.eig || !prog_fremd(lg.p, lg.n, x, lg.syscore, 0)) continue;
        if (!strncasecmp(x->name, name, strlen(name))) r = 1;
        else if (!strcmp(x->name, "payload.elf") && prog_kurz(x, jetzt_s)) r = -1;
    }
    free(lg.p);
    return r;
}
/* NEU 1.4 (Rückmeldungen #260 und #276, 27.11.2026, zugriff.h zugriff_quelle_eingebunden): nutzt eine Einbindung etwas aus pfad (oder darunter) als
 * Quelle, liegt ein Einhängepunkt in pfad oder liegt pfad in einer eingebundenen Quelle (zugriff_einbindung_trifft)? Nur lesen. */
static int quelle_eingebunden(arena *a, const char *pfad, const char **wo)
{
    if (wo) *wo = NULL;
    if (!pfad || pfad[0] != '/') return -1;
    struct statfs *m = NULL;
    errno = 0;
    int n = getmntinfo(&m, MNT_NOWAIT);
    if (n <= 0 || !m) return -1;
    for (int i = 0; i < n; i++) {
        int t = zugriff_einbindung_trifft(m[i].f_mntfromname, m[i].f_mntonname, pfad);   /* Codex-Prüfung 561: Vergleich am PC geprüft */
        if (t != 0) { if (wo) *wo = a_kopie(a, m[i].f_mntonname); return t > 0 ? 1 : -1; }
    }
    return 0;
}
/* NEU 1.3 (21.11.2026, Rückmeldung): welche nachgeladenen Programme laufen (wie prog_fremd) - nur die Namen, klein, ohne .elf, ohne PS5 Cleanup
 * selbst und ohne namenlose payload.elf. Nur lesen, nichts wird angefasst. */
int plattform_hintergrund(char *aus, size_t max)
{
    if (!aus || max < 2) return -1;
    aus[0] = 0;
    prog_lage lg;
    if (!prog_lage_lesen(&lg, false)) { free(lg.p); return -1; }
    int anz = 0; size_t g = 0;
    for (int i = 0; i < lg.n && anz < 20; i++) {
        const prog *x = &lg.p[i];
        if (x->pid == lg.eig || !prog_fremd(lg.p, lg.n, x, lg.syscore, 0) || !strcmp(x->name, "payload.elf") || !strncasecmp(x->name, "ps5cleanup", 10)) continue;
        char nm[32]; size_t j = 0;
        for (const char *q = x->name; *q && j + 1 < sizeof nm; q++) { char c = *q; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-') nm[j++] = c; }
        nm[j] = 0;
        if (j > 4 && !strcmp(nm + j - 4, ".elf")) nm[j - 4] = 0;
        if (!nm[0] || strlen(nm) > 24) continue;
        bool schon = false;   /* doppelt (zwei Fäden desselben Programms) nur einmal */
        for (const char *z = aus; *z && !schon; ) { const char *e = strchr(z, ','); size_t l = e ? (size_t)(e - z) : strlen(z); if (l == strlen(nm) && !strncmp(z, nm, l)) schon = true; z = e ? e + 1 : z + l; }
        if (schon) continue;
        int w = snprintf(aus + g, max - g, "%s%s", g ? "," : "", nm);
        if (w < 0 || (size_t)w >= max - g) { aus[g] = 0; break; }
        g += (size_t)w; anz++;
    }
    free(lg.p);
    return anz;
}
/* NEU 1.6 (#997, da_Chris86 06.12.2026: "kann man die nicht über die PID zuordnen?"): ein namenloses payload.elf ins Protokoll mit Nummer,
 * wer es gestartet hat und seit wann es läuft - sonst ist später nicht nachvollziehbar, welches Programm beendet wurde */
static const char *prog_anzeige(const prog *p, int n, const prog *x, char *b, size_t bn)
{
    if (strcmp(x->name, "payload.elf")) return x->name;
    const prog *e = prog_von(p, n, x->ppid);
    long l = x->start > 0 ? (long)time(NULL) - x->start : -1;
    if (l >= 0) snprintf(b, bn, "payload.elf [PID %d · %s · %ld:%02ld h]", x->pid, e ? e->name : "?", l / 3600, (l / 60) % 60);
    else snprintf(b, bn, "payload.elf [PID %d · %s]", x->pid, e ? e->name : "?");
    return b;
}
/* NEU 1.8 (Arbeitsplan Punkt 2, Freigabe da_Chris86 09.12.2026 07:59): ein zum Löschen gewähltes Spiel bzw. eine App, die gerade läuft,
 * vorher beenden. Belege: FSR4 Showcase lief im Hintergrund (seine PS5), #1368 KamTape (PPSA52005) - die Einbindung ließ sich nicht lösen
 * ("Device busy"). Welche App ein Prozess ist, sagt sceKernelGetAppInfo (App-Nummer vorne, die Kennung steht je nach Firmware an
 * leicht anderer Stelle - wie start/probe.c). Beendet wird mit sceSystemServiceKillApp wie die Oberfläche (start/ps5cleanup.c). */
int sceKernelGetAppInfo(int pid, void *info);
int sceSystemServiceKillApp(int app_id, int how, int reason, int core_dump);
int sceKernelGetAppState(int app_id, int *a, int *b);
static bool app_kennung(int pid, int *app, char kenn[10])
{
    unsigned char info[0x80]; memset(info, 0, sizeof info); kenn[0] = 0; *app = -1;
    if (sceKernelGetAppInfo(pid, info) != 0) return false;
    uint32_t a; memcpy(&a, info, 4); *app = a ? (int)a : -1;
    for (unsigned i = 0; i + 9 <= sizeof info; i++) {
        bool ok = true;
        for (int j = 0; j < 4 && ok; j++) if (info[i + j] < 'A' || info[i + j] > 'Z') ok = false;
        for (int j = 4; j < 9 && ok; j++) if (info[i + j] < '0' || info[i + j] > '9') ok = false;
        if (ok) { memcpy(kenn, info + i, 9); kenn[9] = 0; return *app > 0; }
    }
    return false;
}
/* welche der Titel in liste laufen gerade (höchstens 16)? Anzahl, -1 = Liste der Programme nicht lesbar. PS5 Cleanup selbst nie */
static int titel_finden(const char *liste, int apps[16], char kenn[16][10])
{
    prog *p = malloc(sizeof(prog) * PROG_MAX); int n = p ? prog_liste(p, PROG_MAX) : -1;
    size_t gl = strlen(liste) + 3; char *ganz = malloc(gl);
    if (n <= 0 || !ganz) { free(p); free(ganz); return -1; }
    snprintf(ganz, gl, ",%s,", liste);
    int eigen_app = -1; char eigen_k[10]; app_kennung((int)getpid(), &eigen_app, eigen_k);
    int an = 0;
    for (int i = 0; i < n && an < 16; i++) {
        int app; char k[10]; if (p[i].pid == (int)getpid() || !app_kennung(p[i].pid, &app, k)) continue;
        if (app == eigen_app || !strcmp(k, "PSCL00001") || !strcmp(k, "PSCL00002")) continue;   /* PS5 Cleanup selbst nie (1.8: auch die Oberfläche der ELF) */
        char such[16]; snprintf(such, sizeof such, ",%s,", k); if (!strstr(ganz, such)) continue;
        bool schon = false; for (int j = 0; j < an; j++) if (apps[j] == app) schon = true;
        if (!schon) { apps[an] = app; memcpy(kenn[an], k, 10); an++; }
    }
    free(p); free(ganz);
    return an;
}
/* NEU 2.0 (28.12.2026): nur nachsehen - "CUSA00003,PPSA01234" der offenen Titel (zugriff_titel_offen) */
int plattform_titel_offen(const char *liste, char *aus, size_t max)
{
    if (!aus || max < 2) return -1;
    aus[0] = 0;
    if (!liste || !*liste) return 0;
    int apps[16]; char kenn[16][10]; int an = titel_finden(liste, apps, kenn), z = 0;
    for (int j = 0; j < an; j++) {
        bool schon = false; for (int i = 0; i < j; i++) if (!strcmp(kenn[i], kenn[j])) schon = true;
        if (!schon && kern_titel_an(aus, max, kenn[j])) z++;   /* Prüfung 765 P1 */
    }
    return an < 0 ? -1 : z;
}
/* NEU 2.0 (28.12.2026): hängt noch etwas vom Titel (Spielbereich mit Spielstand, geöffnete PS4-Trophäen)? Kurz nach dem Schließen ist das so -
 * der Spielstand galt dann noch als "in Benutzung" */
static bool titel_spuren(const char *id)
{
    if (titel_laeuft(id) == 1) return true;
    if (strncmp(id, "CUSA", 4)) return false;
    struct statfs *m = NULL; int n = getmntinfo(&m, MNT_NOWAIT);
    for (int i = 0; m && i < n; i++) if (!strncmp(m[i].f_mntonname, "/mnt/pfs/trophy/", 16)) return true;
    return false;
}
/* NEU 2.0 (GTA VI, 28.12.2026 22:41): sceSystemServiceKillApp kommt erst zurück, wenn das Spiel zu ist - oder nach 40 s mit 0x80940017, wenn es nicht
 * reagiert; dann beendet die PS5 es selbst. Darum in einem eigenen Faden, damit so lange dasteht, worauf gewartet wird. Kommt der Auftrag nach
 * 120 s nicht zurück (Durchsicht 29.12.2026), wird nicht länger gewartet - sonst hinge PS5 Cleanup für immer; sein Speicher gehört dann dem Faden */
typedef struct { int app, e; int fertig; } zu_auftrag;
static void *zu_faden(void *x) { zu_auftrag *a = x; a->e = sceSystemServiceKillApp(a->app, -1, 0, 0); __atomic_store_n(&a->fertig, 1, __ATOMIC_RELEASE); return NULL; }
int plattform_titel_beenden(const char *liste, void (*warte)(const char *kenn, int sek), char *aus, size_t max)
{
    if (!aus || max < 2) return -1;
    aus[0] = 0;
    if (!liste || !*liste) return 0;
    int apps[16]; char kenn[16][10]; int an = titel_finden(liste, apps, kenn);
    if (an < 0) return -1;
    int zu = 0; size_t g = 0;
    for (int j = 0; j < an; j++) {
        /* NEU 2.0 (GTA VI auf der .43, 28.12.2026 21:47): speichert ein Spiel gerade und wird damit nicht fertig, wartet die PS5 selbst 40 s und
         * beendet es erst dann - nach rund 50 s war es weg. Bis dahin (höchstens 75 s, vorher 5 s) warten und es zeigen. Nicht abbrechbar: der Auftrag zum
         * Schließen ist dann schon angenommen, das Spiel geht auf jeden Fall zu (Prüfung 767 P3-1/P3-2) */
        zu_auftrag *za = calloc(1, sizeof *za); pthread_t zt; int w = 0, e = 0; bool weg = false, haengt = false;
        if (za) za->app = apps[j];
        if (!za || pthread_create(&zt, NULL, zu_faden, za)) { e = sceSystemServiceKillApp(apps[j], -1, 0, 0); free(za); }
        else {
            bool da = false;
            while (!(da = __atomic_load_n(&za->fertig, __ATOMIC_ACQUIRE) != 0) && w < 1200) { if (warte && w >= 20 && w % 10 == 0) warte(kenn[j], w / 10); usleep(100000); w++; }
            if (da) { pthread_join(zt, NULL); e = za->e; free(za); }
            else { pthread_detach(zt); haengt = true; }
        }
        int bis = haengt ? w : e && w < 50 ? w + 50 : 750;   /* sofort abgelehnt: nur noch 5 s nachsehen */
        if (bis < w + 200 && !haengt && !(e && w < 50)) bis = w + 200;   /* nach dem Fehler der PS5 noch mindestens 20 s */
        while (!(weg = sceKernelGetAppState(apps[j], 0, 0) != 0) && w < bis) {
            if (warte && w >= 20 && w % 10 == 0) warte(kenn[j], w / 10);
            usleep(100000); w++;
        }
        int st = weg ? 0 : e ? 1 : 2, w2 = 0;   /* weg ist weg, auch wenn der Auftrag einen Fehler gemeldet hat */
        const int grenze = strncmp(kenn[j], "CUSA", 4) ? 30 : 80;   /* PS4: auch die geöffneten Trophäen müssen gelöst sein */
        while (st == 0 && w2 < grenze && titel_spuren(kenn[j])) { usleep(100000); w2++; }   /* NEU 2.0: bis zu 3 s (PS4 8 s), bis auch sein Bereich gelöst ist */
        klog_printf("PS5 Cleanup: laufende App %s (0x%x) vor dem Löschen beenden -> 0x%08X, nach %d ms %s\n", kenn[j], apps[j], (unsigned)e, (w + w2) * 100, st == 0 ? "weg" : "noch da");
        int l = snprintf(aus + g, max - g, "%s %d 0x%08X %d\n", kenn[j], st, (unsigned)e, w / 10);
        if (l > 0 && (size_t)l < max - g) g += (size_t)l;
        if (st == 0) zu++;
    }
    return zu;
}
int plattform_fremde_schliessen(char *aus, size_t max)
{
    if (!aus || max < 2) return -1;
    aus[0] = 0;
    prog_lage lg; prog *nach = malloc(sizeof(prog) * PROG_MAX);
    if (!prog_lage_lesen(&lg, true) || !nach) { klog_printf("PS5 Cleanup: Programme schließen - Liste %d, SceSysCore %d: nichts angefasst\n", lg.n, lg.syscore); free(lg.p); free(nach); return -1; }
    char an[96];   /* NEU 1.6: Anzeigename (prog_anzeige) */
    prog *p = lg.p; int n = lg.n, syscore = lg.syscore, eig = lg.eig, hg = lg.hg;
    int *weg = malloc(sizeof(int) * PROG_MAX), wn = 0, zu = 0; size_t g = 0; bool voll = false;
    if (!weg) { free(p); free(nach); return -1; }
#define ZEILE(z, e, nm) do { int w_ = snprintf(aus + g, max - g, "%d %d %s\n", (z), (e), (nm)); if (w_ > 0 && (size_t)w_ < max - g) g += (size_t)w_; else aus[g] = 0; } while (0)
    for (int i = 0; i < n; i++) {
        const prog *x = &p[i];
        if (x->pid == eig || x->pid == hg || !prog_fremd(p, n, x, syscore, 0) || (prog_behalten(x->name) && !prog_auch(x->name))) continue;
        if (max - g < 96 + 112 * (size_t)(wn + 1)) { voll = true; break; }   /* Codex 615 (P2): Platz für die längeren Anzeigenamen (prog_anzeige, bis 96 Zeichen) */   /* Codex-Prüfung 237: Platz für jede Ergebniszeile - sonst hier aufhören */
        /* Codex-Prüfung 237: ein namenloses Programm kann gerade erst starten (ShadowMount benennt sich erst im Startablauf um) - es
         * wird nie beendet (Codex-Prüfung 238: auch eine Wartezeit schützt nicht sicher). ps4mount und Playden haben
         * wie ShadowMount ihren eigenen Ablauf zum Anhalten (prog_behalten). */
        /* da_Chris86 14.11.2026 11:00: läuft seit dem Anhalten von ShadowMount und ps4mount (kern_loeschen.c) - ein Programm ohne Namen wird
         * jetzt beendet, außer ps4mount läuft noch (Anschluss 9032), der eigene Hintergrundteil hat sich nicht gemeldet oder es läuft erst kurz */
        if (!strcmp(x->name, "payload.elf")) {
            if (!hg || port_belegt(9032) != 0) { ZEILE(5, 0, prog_anzeige(p, n, x, an, sizeof an)); continue; }
            if (prog_kurz(x, (long)time(NULL))) { ZEILE(3, 0, prog_anzeige(p, n, x, an, sizeof an)); continue; }
            { int n2 = prog_liste(nach, PROG_MAX); const prog *y = prog_von(nach, n2, x->pid);   /* Codex-Pruefung 254: heisst es jetzt anders (ShadowMount benennt sich im Start um), nicht beenden */
              if (!y || strcmp(y->name, "payload.elf")) { ZEILE(3, 0, prog_anzeige(p, n, x, an, sizeof an)); continue; } }
        }
        int r = kill(x->pid, SIGKILL), e = r ? errno : 0;
        klog_printf("PS5 Cleanup: Programm %s (%d) beenden -> %d (Fehler %d)\n", x->name, x->pid, r, e);
        if (r) { ZEILE(1, e, prog_anzeige(p, n, x, an, sizeof an)); continue; }
        weg[wn++] = i;
    }
    /* bis zu 3 s warten, bis sie wirklich weg sind */
    int nn = 0;
    for (int runde = 0; runde < 15 && wn > 0; runde++) {
        usleep(200000);
        nn = prog_liste(nach, PROG_MAX);
        int da = 0;
        for (int j = 0; j < wn && nn > 0; j++) { const prog *y = prog_von(nach, nn, p[weg[j]].pid); if (y && !strcmp(y->name, p[weg[j]].name)) da++; }
        if (nn > 0 && !da) break;
    }
    for (int j = 0; j < wn; j++) {
        const prog *y = nn > 0 ? prog_von(nach, nn, p[weg[j]].pid) : NULL;
        bool da = nn <= 0 || (y && !strcmp(y->name, p[weg[j]].name));
        ZEILE(da ? 2 : 0, 0, prog_anzeige(p, n, &p[weg[j]], an, sizeof an));
        if (!da) zu++;
    }
    if (voll) ZEILE(4, 0, "-");
#undef ZEILE
    free(p); free(nach); free(weg);
    return zu;
}

