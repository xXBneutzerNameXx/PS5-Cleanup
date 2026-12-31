/* PS5 Cleanup - eigener Startordner /system_ex/app/PSCL00002 (ersetzt die fremde Platzhalter-App FAKE00000)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Vorgehen übernommen aus websrv src/ps5/hbldr.c (ps5-payload-dev/websrv, John Törnblom, GPL-3.0-or-later):
 * remount_system_ex() und fakeapp_create_if_missing() - dort für FAKE00000, hier für die EIGENE Kennung PSCL00002.
 * Sony startet eine solche App nur aus /system_ex/app/<Kennung>/ (websrv hbldr.c, SDK samples/install_app/Makefile).
 *
 * Freigabe da_Chris86 29.10.2026 21:23 (Ausnahme zur Regel "/system_ex nie anfassen", klar begrenzt):
 *  - nur der eigene Ordner /system_ex/app/PSCL00002 wird angelegt; bei der Selbstentfernung werden NUR seine eigenen
 *    Dateien wieder gelöscht;
 *  - bestehende Sony-Dateien werden nur gelesen und kopiert (NPXS40106/eboot.bin -> eigene eboot.bin);
 *  - fremde Dateien und FAKE00000 bleiben unangetastet;
 *  - enthält der Zielordner fremde oder nicht eindeutig zu PS5 Cleanup gehörende Inhalte: nichts überschreiben;
 *  - der vorherige Einhängezustand von /system_ex wird danach wiederhergestellt.
 * Eindeutig "unser" ist der Ordner nur mit der Markierungsdatei und ausschließlich den eigenen Dateien darin.
 */
#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/time.h>
#include <ps5/klog.h>
/* NEU 1.1 (da_Chris86 15.11.2026): Sprache der Meldungen des Hintergrundteils - 1 = Englisch. ps5cleanup.c setzt sie nach der
 * Systemsprache und übernimmt beim Auftrag zur Selbstentfernung die in PS5 Cleanup eingestellte Sprache. Eine (schwache) Definition
 * für alle Dateien, die diese Kopfdatei einbinden. */
__attribute__((weak)) int SW_EN = 0;
#ifndef SWT
#define SWT(de, en) (SW_EN ? (en) : (de))
#endif

#ifndef SO_WURZEL
#define SO_WURZEL   ""            /* nur der PC-Test setzt hier einen Testordner davor (test/start) */
#endif
#ifndef SO_ID   /* NEU 1.4: die Testfassung "probe" startet unter der Kennung der Kachel (-DSO_ID=\"PSCL00001\") */
#define SO_ID       "PSCL00002"
#endif
#define SO_DIR      SO_WURZEL "/system_ex/app/" SO_ID
#define SO_SYS      SO_DIR "/sce_sys"
#define SO_PARAMP   SO_SYS "/param.json"
#define SO_EBOOT    SO_DIR "/eboot.bin"
#define SO_MARKE    SO_DIR "/.ps5cleanup_start"
#define SO_PSNOW    SO_WURZEL "/system_ex/app/NPXS40106/eboot.bin"
#define SO_MODUL    SO_DIR "/sce_module"
#define SO_LIBC     SO_MODUL "/libc.prx"
/* NEU 1.8 (PS5-Tests 13.12.2026, FW 13.60 und 1.7 ebenso): die Oberfläche lief bisher als Sony-Programm (PS Now), dessen Inhalt beim Start
 * per Debugger gegen die Oberfläche getauscht wurde (start_hbldr.c, Weg aus websrv). Jedes Einfrieren meldete "mDBG: Debug suspend sync
 * failed"; wurde sie nach dem Zurückholen erneut eingefroren oder beendet, stürzte der Kernel ab (a53mm_is_rings_suspended). websrv führte
 * das selbst als bekannten Fehler. Jetzt liegt im Startordner das signierte App-Programm, das diese ELF ohnehin mitbringt (app_kachel.c),
 * und Sony startet es wie jede App - ohne Debugger (wie SDK samples/install_app). Nur Fassungen mit eingebetteter App und Hintergrund. */
#if defined(HG_ELF) && defined(APP_EBOOT) && !defined(KACHEL_PROBE)
#ifndef SO_MIT_APP
#define SO_MIT_APP 1
#endif
extern const unsigned char app_eboot[], app_eboot_ende[], app_libc[], app_libc_ende[];   /* NEU 2.0 (29.12.2026): gepackt */
#include "gepackt.h"
#endif
static const char SO_MARKE_TEXT[] = "PS5CLEANUP-STARTORDNER\n";
static const char SO_PARAM[] =
"{\n"
"  \"applicationCategoryType\": 0,\n"
"  \"attribute\": 1,\n"
"  \"attribute2\": 0,\n"
"  \"attribute3\": 4,\n"
"  \"titleId\": \"" SO_ID "\",\n"
"  \"contentId\": \"IV9999-" SO_ID "_00-PS5CLEANUPSTART0\",\n"
"  \"localizedParameters\": {\n"
"    \"defaultLanguage\": \"en-US\",\n"
"    \"en-US\": { \"titleName\": \"PS5 Cleanup\" },\n"
"    \"de-DE\": { \"titleName\": \"PS5 Cleanup\" }\n"
"  }\n"
"}\n";

#define SO_IOV(x) { (void *)(x), (x) ? strlen(x) + 1 : 0 }
/* 1 = schreibgeschützt eingehängt, 0 = beschreibbar, -1 = unbekannt */
static int so_ist_ro(void)
{
    struct statfs s;
    if (statfs(SO_WURZEL "/system_ex", &s)) return -1;
    return (s.f_flags & MNT_RDONLY) ? 1 : 0;
}
/* da_Chris86 14.11.2026 16:36: letzter nmount-Versuch fuers Protokoll (-99 = kein Versuch) */
static __attribute__((unused)) int so_nm_r = -99, so_nm_e = 0;
/* wie websrv remount_system_ex(); ro=1 stellt "schreibgeschützt" wieder her */
static int so_umhaengen(int ro)
{
    struct iovec iov[] = {
        SO_IOV("from"),      SO_IOV("/dev/ssd0.system_ex"),
        SO_IOV("fspath"),    SO_IOV("/system_ex"),
        SO_IOV("fstype"),    SO_IOV("exfatfs"),
        SO_IOV("large"),     SO_IOV("yes"),
        SO_IOV("timezone"),  SO_IOV("static"),
        SO_IOV("async"),     SO_IOV(NULL),
        SO_IOV("ignoreacl"), SO_IOV(NULL),
        /* PS5-Tests 30.10.2026 00:14/00:21 (mount_varianten.elf): Nach dem Einschalten lässt sich /system_ex genau EINMAL
         * beschreibbar machen; nach dem Zurückstellen meldet nmount bis zum nächsten Neustart "Erfolg", es bleibt aber
         * schreibgeschützt - mit und ohne "rw"/"noro". Darum die ursprüngliche, auf der PS5 bestätigte Optionsliste (wie websrv,
         * Rückstellung: MNT_RDONLY, Codex 29.10. 23:57 bestätigt) und IMMER den tatsächlichen Zustand per statfs prüfen. */
    };
    int r = nmount(iov, sizeof iov / sizeof iov[0], MNT_UPDATE | (ro ? MNT_RDONLY : 0));
    int e = errno;
    so_nm_r = r; so_nm_e = r ? e : 0;
    klog_printf("PS5 Cleanup: /system_ex umhängen -> %s: nmount %d (errno %d), danach schreibgeschützt=%d\n", ro ? "ro" : "rw", r, r ? e : 0, so_ist_ro());
    errno = e;
    return r;
}
/* NEU 1.1 (15.11.2026): die Marke SO_OFFEN ("/system_ex in dieser Sitzung von uns geöffnet") wird nicht mehr angelegt. Seit 14.11.2026
 * stellt PS5 Cleanup /system_ex nicht mehr zurück (bleibt bis zum Neustart beschreibbar, wie ShadowMountPlus) - die Marke wurde nur noch
 * ins Protokoll geschrieben. Eine alte Marke aus 1.0.7 bis 1.0.10 wird beim Beenden und bei der Selbstentfernung weggeräumt.
 * (Entfernt: so_schuetzen, so_bootzeit, so_offen_merken, so_offen_von_uns.) */
#define SO_OFFEN    SO_WURZEL "/user/temp/ps5cleanup_system_ex_offen"
/* /system_ex für diese Sitzung beschreibbar machen. 1 = beschreibbar, -2 = in dieser Sitzung nicht mehr möglich, -1 = Fehler */
static __attribute__((unused)) int so_oeffnen(char *t, size_t tl)   /* 1.0.8: nicht jede Datei braucht sie */
{
    t[0] = 0;
    int ro = so_ist_ro();
    if (ro < 0) { snprintf(t, tl, SWT("Einhängezustand von /system_ex unbekannt - nichts verändert.", "Mount state of /system_ex unknown - nothing changed.")); return -1; }
    if (ro == 0) return 1;
    if (so_umhaengen(0)) { snprintf(t, tl, SWT("/system_ex ließ sich nicht beschreibbar machen (%s).", "/system_ex could not be made writable (%s)."), strerror(errno)); return -1; }
    int z = so_ist_ro();
    if (z == 1) { snprintf(t, tl, SWT("/system_ex lässt sich in dieser Sitzung nicht mehr beschreibbar machen.", "/system_ex cannot be made writable again in this session.")); return -2; }
    if (z < 0) { snprintf(t, tl, SWT("Einhängezustand von /system_ex nach dem Umhängen unbekannt.", "Mount state of /system_ex unknown after remounting.")); return -1; }
    return 1;
}
/* Schreibschutz wiederherstellen, wenn WIR ihn in dieser Sitzung aufgehoben haben. 1 = zurückgestellt, 0 = nichts zu tun, -1 = Fehler */
static __attribute__((unused)) int so_zurueck(void)   /* 1.0.8: nicht jede Datei braucht sie */
{
    /* da_Chris86 14.11.2026 18:38: /system_ex bleibt nach dem Öffnen bis zum Neustart beschreibbar - wie ShadowMountPlus
     * (src/main.c ruft beim Start remount_system_ex() auf und stellt nie zurück). Unser Zurückstellen machte /system_ex für den
     * Rest der Sitzung unbenutzbar (alle Fälle in den Protokollen 09.11.-14.11.2026). Nur noch eine alte Marke wegräumen. */
    unlink(SO_OFFEN);   /* NEU 1.1: alte Marke aus 1.0.7 bis 1.0.10 (wird nicht mehr angelegt) */
    return 0;
}
static int so_datei(const char *p, off_t groesse)   /* echte Datei (keine Verknüpfung), -1 = beliebige Größe */
{
    struct stat st;
    return !lstat(p, &st) && S_ISREG(st.st_mode) && (groesse < 0 || st.st_size == groesse);
}
static int so_nur(const char *ordner, const char *const *erlaubt)   /* 1 = nur diese Namen im Ordner */
{
    DIR *d = opendir(ordner);
    if (!d) return 0;
    struct dirent *e; int ok = 1;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        int gefunden = 0;
        for (int i = 0; erlaubt[i]; i++) if (!strcmp(e->d_name, erlaubt[i])) gefunden = 1;
        if (!gefunden) { ok = 0; break; }
    }
    closedir(d);
    return ok;
}
/* 1 = eindeutig der eigene Ordner (Markierung + nur eigene Inhalte), 0 = gibt es nicht, -1 = fremd/unklar */
static int so_zustand(void)
{
    struct stat st;
    if (lstat(SO_DIR, &st)) return errno == ENOENT ? 0 : -1;
    if (!S_ISDIR(st.st_mode)) return -1;
    if (!so_datei(SO_MARKE, (off_t)(sizeof SO_MARKE_TEXT - 1))) return -1;
    char puf[64] = {0};
    int fd = open(SO_MARKE, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return -1;
    ssize_t n = read(fd, puf, sizeof puf - 1); close(fd);
    if (n != (ssize_t)(sizeof SO_MARKE_TEXT - 1) || memcmp(puf, SO_MARKE_TEXT, (size_t)n)) return -1;
    static const char *const oben[] = { ".ps5cleanup_start", "eboot.bin", "sce_sys", "sce_module", NULL };   /* NEU 1.8: sce_module (App-Programm) */
    static const char *const unten[] = { "param.json", NULL };
    static const char *const modul[] = { "libc.prx", NULL };
    if (!so_nur(SO_DIR, oben)) return -1;
    if (!lstat(SO_EBOOT, &st) && !S_ISREG(st.st_mode)) return -1;
    if (!lstat(SO_SYS, &st)) { if (!S_ISDIR(st.st_mode) || !so_nur(SO_SYS, unten)) return -1; if (!lstat(SO_PARAMP, &st) && !S_ISREG(st.st_mode)) return -1; }
    if (!lstat(SO_MODUL, &st)) { if (!S_ISDIR(st.st_mode) || !so_nur(SO_MODUL, modul)) return -1; if (!lstat(SO_LIBC, &st) && !S_ISREG(st.st_mode)) return -1; }
    return 1;
}
static int so_schreiben(const char *p, const void *d, size_t n, mode_t m)
{
    int fd = open(p, O_CREAT | O_TRUNC | O_WRONLY | O_NOFOLLOW, m);
    if (fd < 0) return -1;
    size_t ges = 0;
    while (ges < n) { ssize_t w = write(fd, (const char *)d + ges, n - ges); if (w < 0 && errno == EINTR) continue; if (w <= 0) { close(fd); return -1; } ges += (size_t)w; }
    return close(fd) ? -1 : 0;
}
static __attribute__((unused)) unsigned char *so_lesen(const char *p, size_t *n)
{
    struct stat st; *n = 0;
    if (lstat(p, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0) return NULL;
    int fd = open(p, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return NULL;
    unsigned char *b = malloc((size_t)st.st_size);
    size_t ges = 0;
    while (b && ges < (size_t)st.st_size) { ssize_t r = read(fd, b + ges, (size_t)st.st_size - ges); if (r < 0 && errno == EINTR) continue; if (r <= 0) { free(b); b = NULL; break; } ges += (size_t)r; }
    close(fd);
    if (b) *n = ges;
    return b;
}
#ifdef SO_MIT_APP
/* 1 = echte Datei mit genau dem Inhalt des gepackten Teils (die Fassung im Startordner ist die mitgebrachte). NEU 2.0: über die Prüfsumme - so muss bei
 * jedem gewöhnlichen Start nichts ausgepackt werden */
static __attribute__((unused)) int so_wie_gepackt(const char *p, const unsigned char *d, const unsigned char *ende)
{
    const unsigned char *soll = gp_summe(d, (size_t)(ende - d)); const size_t n = gp_groesse(d, (size_t)(ende - d));
    if (!soll || !so_datei(p, (off_t)n)) return 0;
    int fd = open(p, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    static unsigned char b[65536]; unsigned char h[32];
    size_t ges = 0; int ok = 1; gp_sha s; gp_sha_anfang(&s);
    while (ok && ges < n) {
        ssize_t r = read(fd, b, n - ges < sizeof b ? n - ges : sizeof b);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) ok = 0; else { gp_sha_dazu(&s, b, (size_t)r); ges += (size_t)r; }
    }
    close(fd);
    gp_sha_ende(&s, h);
    return ok && !memcmp(h, soll, 32);
}
#endif
/* Startordner bereitstellen. 0 = bereit; sonst Fehler (Text in t). *umgehaengt: 1 = /system_ex wurde dafür kurz beschreibbar gemacht */
#ifdef SO_MIT_APP
static __attribute__((unused)) int so_einrichten_mit(char *t, size_t tl, int *umgehaengt, const unsigned char *eb, size_t n, const unsigned char *lb, size_t ln);
static __attribute__((unused)) int so_einrichten(char *t, size_t tl, int *umgehaengt)   /* NEU 2.0: erst auspacken - geht das nicht, ist nichts verändert */
{
    *umgehaengt = 0; t[0] = 0;
    if (so_zustand() == 1 && so_wie_gepackt(SO_EBOOT, app_eboot, app_eboot_ende) && so_wie_gepackt(SO_LIBC, app_libc, app_libc_ende)
        && so_datei(SO_PARAMP, (off_t)(sizeof SO_PARAM - 1))) return 0;   /* schon bereit */
    size_t n = 0, ln = 0; int gp = 0;
    unsigned char *eb = gp_auspacken(app_eboot, (size_t)(app_eboot_ende - app_eboot), &n, &gp);
    unsigned char *lb = eb ? gp_auspacken(app_libc, (size_t)(app_libc_ende - app_libc), &ln, &gp) : NULL;
    int r = -1;
    if (eb && lb) r = so_einrichten_mit(t, tl, umgehaengt, eb, n, lb, ln);
    else snprintf(t, tl, "%s", gp == 1 ? SWT("Zu wenig Speicher - Start nicht möglich.", "Not enough memory - cannot start.")
                                       : SWT("Diese Datei ist beschädigt - bitte PS5 Cleanup noch einmal herunterladen.", "This file is damaged - please download PS5 Cleanup again."));
    free(eb); free(lb);
    return r;
}
static __attribute__((unused)) int so_einrichten_mit(char *t, size_t tl, int *umgehaengt, const unsigned char *eb, size_t n, const unsigned char *lb, size_t ln)
#else
static __attribute__((unused)) int so_einrichten(char *t, size_t tl, int *umgehaengt)   /* 1.0.8: nicht jede Datei braucht sie */
#endif
{
    *umgehaengt = 0; t[0] = 0;
    int z = so_zustand();
    if (z < 0) { snprintf(t, tl, SWT("Der Ordner %s gehört nicht eindeutig zu PS5 Cleanup - es wird nichts überschrieben.", "The folder %s does not clearly belong to PS5 Cleanup - nothing is overwritten."), SO_DIR); return -1; }
    struct stat st;
#ifdef SO_MIT_APP
    /* NEU 1.8: das mitgebrachte App-Programm (eboot.bin + sce_module/libc.prx) statt der Sony-Datei - keine Sony-Datei mehr nötig */
    unsigned char *eboot = NULL;   /* "schon bereit" hat so_einrichten vor dem Auspacken geprüft */
#else
    if (lstat(SO_PSNOW, &st) || !S_ISREG(st.st_mode)) { snprintf(t, tl, SWT("Die Sony-Datei %s fehlt - Start nicht möglich.", "The Sony file %s is missing - cannot start."), SO_PSNOW); return -1; }
    if (z == 1 && so_datei(SO_EBOOT, st.st_size) && so_datei(SO_PARAMP, (off_t)(sizeof SO_PARAM - 1))) return 0;   /* schon bereit */
    size_t n = 0; unsigned char *eboot = so_lesen(SO_PSNOW, &n);                     /* Sony-Datei: nur lesen */
    if (!eboot) { snprintf(t, tl, SWT("%s ließ sich nicht lesen - Start nicht möglich.", "%s could not be read - cannot start."), SO_PSNOW); return -1; }
    const unsigned char *eb = eboot;
#endif
    int ro = so_ist_ro();
    if (ro < 0) { free(eboot); snprintf(t, tl, SWT("Der Einhängezustand von /system_ex ist unbekannt - nichts verändert.", "The mount state of /system_ex is unknown - nothing changed.")); return -1; }
    if (ro) {
        if (so_umhaengen(0)) { free(eboot); snprintf(t, tl, SWT("/system_ex ließ sich nicht beschreibbar machen (%s).", "/system_ex could not be made writable (%s)."), strerror(errno)); return -1; }
        if (so_ist_ro() != 0) {   /* PS5: nur einmal pro Einschalten möglich (Tests 30.10.2026) - nichts verändert */
            free(eboot);
            snprintf(t, tl, SWT("PS5 Cleanup lässt sich erst nach einem Neustart der PS5 wieder starten.", "PS5 Cleanup can only be started again after restarting the PS5."));
            return -1;
        }
        *umgehaengt = 1;
    }
    int f = 0;
    if (z == 0) {   /* neu: Ordner, dann SOFORT die Markierung (so bleibt nie ein unmarkierter eigener Ordner) */
        if (mkdir(SO_DIR, 0755)) f = 1;
        else if (so_schreiben(SO_MARKE, SO_MARKE_TEXT, sizeof SO_MARKE_TEXT - 1, 0644)) f = 1;
    }
    if (!f && lstat(SO_SYS, &st) && mkdir(SO_SYS, 0755)) f = 1;
    if (!f && so_schreiben(SO_PARAMP, SO_PARAM, sizeof SO_PARAM - 1, 0644)) f = 1;
#ifdef SO_MIT_APP
    if (!f && lstat(SO_MODUL, &st) && mkdir(SO_MODUL, 0755)) f = 1;
    if (!f && so_schreiben(SO_LIBC, lb, ln, 0755)) f = 1;
#endif
    if (!f && so_schreiben(SO_EBOOT, eb, n, 0755)) f = 1;
    int fe = errno;
    free(eboot);
    /* /system_ex bleibt danach beschreibbar bis zum Neustart (14.11.2026, siehe so_zurueck) - auch nach einem Fehler */
    if (f) { snprintf(t, tl, SWT("Der Startordner %s ließ sich nicht anlegen (%s).", "The start folder %s could not be created (%s)."), SO_DIR, strerror(fe)); return -1; }
    return so_zustand() == 1 ? 0 : -1;
}
/* Eigene Startdateien entfernen (Selbstentfernung). 1 = entfernt, 0 = war nicht da, -1 = Fehler/fremd (Text in t),
 * -2 = /system_ex ist in dieser Sitzung nicht mehr beschreibbar (nichts verändert; da_Chris86 30.10.2026 00:26: dann ohne Hinweis lassen) */
static __attribute__((unused)) int so_entfernen(char *t, size_t tl)   /* 1.0.8: nicht jede Datei braucht sie */
{
    t[0] = 0;
    int z = so_zustand();
    if (z == 0) return 0;
    if (z < 0) { snprintf(t, tl, SWT("%s gehört nicht eindeutig zu PS5 Cleanup - nicht gelöscht.", "%s does not clearly belong to PS5 Cleanup - not deleted."), SO_DIR); return -1; }
    int ro = so_ist_ro();
    if (ro < 0) { snprintf(t, tl, SWT("Einhängezustand von /system_ex unbekannt - Startordner nicht gelöscht.", "Mount state of /system_ex unknown - start folder not deleted.")); return -1; }
    if (ro && so_umhaengen(0)) { snprintf(t, tl, SWT("/system_ex ließ sich nicht beschreibbar machen (%s) - Startordner bleibt.", "/system_ex could not be made writable (%s) - the start folder stays."), strerror(errno)); return -1; }
    if (ro) {
        int z2 = so_ist_ro();
        if (z2 < 0) { snprintf(t, tl, SWT("Einhängezustand von /system_ex nach dem Umhängen unbekannt - Startordner nicht gelöscht.", "Mount state of /system_ex unknown after remounting - start folder not deleted.")); return -1; }   /* Review 30.10.2026 */
        if (z2 == 1) { snprintf(t, tl, SWT("/system_ex ist in dieser Sitzung nicht mehr beschreibbar - Startordner bleibt (nichts verändert).", "/system_ex is no longer writable in this session - the start folder stays (nothing changed).")); return -2; }
    }
    int f = 0;
    if (!access(SO_LIBC, F_OK) && unlink(SO_LIBC)) f = 1;     /* NEU 1.8: App-Programm im Startordner */
    if (!f && !access(SO_MODUL, F_OK) && rmdir(SO_MODUL)) f = 1;
    if (!f && !access(SO_EBOOT, F_OK) && unlink(SO_EBOOT)) f = 1;
    if (!f && !access(SO_PARAMP, F_OK) && unlink(SO_PARAMP)) f = 1;
    if (!f && !access(SO_SYS, F_OK) && rmdir(SO_SYS)) f = 1;
    if (!f && unlink(SO_MARKE)) f = 1;
    if (!f && rmdir(SO_DIR)) f = 1;
    int fe = errno;
    unlink(SO_OFFEN);   /* NEU 1.1: alte Marke aus 1.0.7 bis 1.0.10 (wird nicht mehr angelegt); /system_ex bleibt bis zum Neustart beschreibbar */
    if (f) { snprintf(t, tl, SWT("Startordner %s nicht ganz gelöscht (%s).", "Start folder %s not completely deleted (%s)."), SO_DIR, strerror(fe)); return -1; }
    return 1;
}
