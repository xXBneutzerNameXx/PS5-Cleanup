/* PS5 Cleanup 1.4 - die App mit eigener Kachel installieren, erkennen, entfernen - siehe app_kachel.h
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Schreibende Aufrufe nur hier und nur unter /data/homebrew/PSCL00001 (Bau-Prüfung in bauen_release.sh). Die Testfassung
 * (-DSIMULATION) enthält keinen einzigen schreibenden oder löschenden Aufruf - sie kann die App nur erkennen.
 */
#include "app_kachel.h"
#include <string.h>
#include "../app/version_vgl.h"   /* NEU 1.5 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/param.h>
#include <sys/stat.h>
#ifndef __linux__   /* PC-Test (test/start): ohne Prozessliste */
#include <sys/sysctl.h>
#include <sys/user.h>
#include <sys/time.h>
#endif
#include <ps5/klog.h>

extern int SW_EN;
#ifndef SWT
#define SWT(de, en) (SW_EN ? (en) : (de))
#endif

#define APP_MARKE      APP_ORDNER "/.ps5cleanup_app"
#define APP_MARKE_NEU  APP_ORDNER "/.ps5cleanup_app_neu"   /* NEU 1.4 (Codex-Prüfung 529): Installation begonnen - der Ordner gehört uns, ist aber noch nicht fertig */
#define APP_EBOOT_P    APP_ORDNER "/eboot.bin"
#define APP_LIBC_P     APP_ORDNER "/sce_module/libc.prx"
#define APP_PARAM_P    APP_ORDNER "/sce_sys/param.json"
#define APP_ICON_P     APP_ORDNER "/sce_sys/icon0.png"
#define APP_META       SO_WURZEL "/user/appmeta/" APP_ID   /* NEU 1.7 (Punkt 5): Sonys Kopie von sce_sys (Anzeige der Version) */
#ifndef APP_KENNUNG
#define APP_KENNUNG "keine"
#endif
#ifndef APP_VERSION
#define APP_VERSION "0"
#endif
/* NEU 1.5 (Arbeitsplan Punkt 7): die Markierung trägt auch die Version ("v1.5") - so weiß jede Start-ELF, ob die App älter ist */
static const char APP_MARKE_TEXT[] = "PS5CLEANUP-APP " APP_KENNUNG " v" APP_VERSION "\n";
#define APP_MARKE_KOPF "PS5CLEANUP-APP "

#ifdef APP_EBOOT   /* die App, die diese ELF mitbringt (bauen_release.sh: app/ps5app/bauen_app.sh) */
#define APP_EINBINDEN(name, datei)                                          \
  __asm__(".section .rodata\n.global " #name "\n.balign 16\n" #name ":\n"   \
          ".incbin \"" datei "\"\n.global " #name "_ende\n" #name "_ende:\n" \
          ".byte 0\n.previous\n");                                          \
  extern const unsigned char name[], name##_ende[];
APP_EINBINDEN(app_eboot, APP_EBOOT)   /* NEU 2.0 (29.12.2026): eboot.bin und libc.prx gepackt (gepackt.h), param.json und Bild wie bisher */
APP_EINBINDEN(app_libc, APP_LIBC)
#include "gepackt.h"
APP_EINBINDEN(app_param, APP_PARAM)
APP_EINBINDEN(app_icon, APP_ICON)
#endif

static int ist_datei(const char *p, off_t *gr) { struct stat s; if (lstat(p, &s) || !S_ISREG(s.st_mode)) return 0; if (gr) *gr = s.st_size; return 1; }
static int ist_ordner(const char *p) { struct stat s; return lstat(p, &s) == 0 && S_ISDIR(s.st_mode); }
/* Inhalt der Markierung (höchstens n-1 Zeichen), 0 = keine eigene Markierung */
static int marke_lesen(char *b, size_t n)
{
    off_t g = 0;
    if (!ist_datei(APP_MARKE, &g) || g <= 0 || (size_t)g >= n) return 0;
    int fd = open(APP_MARKE, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    ssize_t r = read(fd, b, n - 1); close(fd);
    if (r <= 0) return 0;
    b[r] = 0;
    return !strncmp(b, APP_MARKE_KOPF, sizeof APP_MARKE_KOPF - 1);
}
#define APP_MARKE_NEU_TEXT "PS5CLEANUP-APP-NEU\n"
/* Codex-Prüfung 530: nur mit genau unserem Inhalt */
static int marke_neu_da(void)
{
    off_t g = 0; char b[32];
    if (!ist_datei(APP_MARKE_NEU, &g) || g != (off_t)(sizeof APP_MARKE_NEU_TEXT - 1)) return 0;
    int fd = open(APP_MARKE_NEU, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    ssize_t r = read(fd, b, sizeof b); close(fd);
    return r == (ssize_t)(sizeof APP_MARKE_NEU_TEXT - 1) && !memcmp(b, APP_MARKE_NEU_TEXT, (size_t)r);
}
/* NEU 1.4 (Codex-Prüfung 529): gibt es unter dieser Kennung überhaupt etwas (Ordner, Datei oder Verknüpfung)? */
int app_ordner_da(void) { struct stat s; return lstat(APP_ORDNER, &s) == 0; }
/* ... und gehört er uns (fertige Markierung oder begonnene Installation)? */
static int ordner_eigen(void) { char m[128]; return ist_ordner(APP_ORDNER) && (marke_lesen(m, sizeof m) || marke_neu_da()); }
#define APP_KACHEL_ORDNER SO_WURZEL "/user/app/" APP_ID
static int datei_hat(const char *p, const char *was)
{
    off_t g = 0; char b[4096];
    if (!ist_datei(p, &g) || g <= 0 || g >= (off_t)sizeof b) return 0;
    int fd = open(p, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    ssize_t r = read(fd, b, sizeof b - 1); close(fd);
    if (r <= 0) return 0;
    b[r] = 0;
    return strstr(b, was) != NULL;
}
int app_kachel_eingetragen(void)
{
    if (!ist_ordner(APP_KACHEL_ORDNER)) return 0;
    /* PS5-Test 23.11.2026: ShadowMount legt mount.lnk auch in die noch eingetragene Web-Kachel - solange deren Markierung da ist,
     * ist das nicht die Kachel der App */
    if (ist_datei(APP_KACHEL_ORDNER "/.ps5cleanup_kachel", NULL)) return 0;
    char l[300] = ""; int fd = open(APP_KACHEL_ORDNER "/mount.lnk", O_RDONLY | O_NOFOLLOW);
    if (fd >= 0) {
        ssize_t n = read(fd, l, sizeof l - 1); close(fd);
        if (n > 0) { l[n] = 0; while (n > 0 && (l[n - 1] == '\n' || l[n - 1] == '\r')) l[--n] = 0;
                     if (!strcmp(l, "/data/homebrew/" APP_ID)) return 1; }   /* so schreibt ShadowMount ihn (PS5-Test 22.11.2026) */
    }
    return datei_hat(APP_KACHEL_ORDNER "/sce_sys/param.json", "PS5CLEANUP000001");
}
/* NEU 1.4: hat ShadowMount die App schon aufgegriffen? Dann steht in /user/app/PSCL00001 eine mount.lnk, die auf unseren App-Ordner zeigt
 * (auch dann, wenn dort noch die Web-Kachel der ELF liegt - so war es im PS5-Test 23.11.2026). Nur lesen. */
int app_mount_lnk_da(void)
{
    char l[300] = ""; int fd = open(APP_KACHEL_ORDNER "/mount.lnk", O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    ssize_t n = read(fd, l, sizeof l - 1); close(fd);
    if (n <= 0) return 0;
    l[n] = 0; while (n > 0 && (l[n - 1] == '\n' || l[n - 1] == '\r')) l[--n] = 0;
    return !strcmp(l, "/data/homebrew/" APP_ID);
}
/* NEU 1.4 (Codex-Prüfung 529): startfähig nur mit allen Pflichtdateien (bis hier reichte eboot.bin) */
int app_ist_da(void)
{
    char m[128];
    return ist_ordner(APP_ORDNER) && marke_lesen(m, sizeof m) && ist_datei(APP_EBOOT_P, NULL) && ist_datei(APP_LIBC_P, NULL) && ist_datei(APP_PARAM_P, NULL);
}
/* NEU 1.5 (Arbeitsplan Punkt 7): Version der installierten App laut Markierung mit der eigenen vergleichen - 1 diese ELF ist neuer,
 * 0 gleich, -1 die App ist neuer, -2 keine eigene App. Eine Markierung ohne Version (1.4) gilt als älter. Nur lesen. */
int app_version_vgl(char *app_v, size_t n)
{
    char m[128]; if (n) app_v[0] = 0;
    if (!app_ist_da() || !marke_lesen(m, sizeof m)) return -2;
    const char *v = strstr(m, " v");
    if (v) { v += 2; size_t o = 0; while (o + 1 < n && ((v[o] >= '0' && v[o] <= '9') || v[o] == '.')) { app_v[o] = v[o]; o++; } if (n) app_v[o] = 0; }
    return version_vgl(APP_VERSION, n && app_v[0] ? app_v : "0");
}
int app_teile_heil(void)
{
#ifdef APP_EBOOT
    return gp_heil(app_eboot, (size_t)(app_eboot_ende - app_eboot)) && gp_heil(app_libc, (size_t)(app_libc_ende - app_libc));
#else
    return 1;
#endif
}
int app_ist_aktuell(void)
{
#ifdef APP_EBOOT
    char m[128]; off_t g1 = 0, g2 = 0, g3 = 0, g4 = 0;
    return app_ist_da() && marke_lesen(m, sizeof m) && !strcmp(m, APP_MARKE_TEXT) && !marke_neu_da()
           && ist_datei(APP_EBOOT_P, &g1) && (size_t)g1 == gp_groesse(app_eboot, (size_t)(app_eboot_ende - app_eboot))
           && ist_datei(APP_LIBC_P, &g2) && (size_t)g2 == gp_groesse(app_libc, (size_t)(app_libc_ende - app_libc))
           && ist_datei(APP_PARAM_P, &g3) && (size_t)g3 == (size_t)(app_param_ende - app_param)
           && ist_datei(APP_ICON_P, &g4) && (size_t)g4 == (size_t)(app_icon_ende - app_icon);
#else
    return 0;
#endif
}

#ifdef __linux__   /* PC-Test: Helfer und App-Prozess vorgeben (APP_TEST_HELFER, APP_TEST_PROZESS) */
int app_helfer(char *name, size_t n) { const char *h = getenv("APP_TEST_HELFER"); if (n) snprintf(name, n, "%s", h ? h : ""); return h && h[0] ? 1 : 0; }
int app_prozess(void) { const char *p = getenv("APP_TEST_PROZESS"); return p ? atoi(p) : -1; }
int app_kstuff_alter(void) { const char *p = getenv("APP_TEST_KSTUFF_ALTER"); return p ? atoi(p) : -1; }
int app_prozess_von(const char *id) { const char *p = getenv(strcmp(id, APP_ID) ? "UI_TEST_PROZESS" : "APP_TEST_PROZESS"); return p ? atoi(p) : -1; }
int app_eboot_pfade(char *aus, size_t n) { if (n) aus[0] = 0; return 0; }
int app_sm_laeuft(void) { const char *p = getenv("APP_TEST_SM"); return p ? atoi(p) : 0; }   /* NEU 2.0 (B16) */
int app_oeffnen(void) { const char *p = getenv("APP_TEST_OEFFNEN"); return p ? atoi(p) : 0; }
#else
/* ---- Prozessliste (nur lesen, wie app/plattform_ps5.c plattform_prozessliste) */
typedef int (*proz_fn)(const struct kinfo_proc *ki, const char *pfad, void *ctx);   /* != 0: aufhören, Rückgabe */
static int prozesse(proz_fn fn, void *ctx)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || n == 0) return -1;
    n += n / 4 + 4096;
    unsigned char *b = malloc(n);
    if (!b) return -1;
    if (sysctl(mib, 4, b, &n, NULL, 0) != 0) { free(b); return -1; }
    /* NEU 1.6 (PS5-Test da_Chris86 07.12.2026, Kernel-Protokoll voll mit "[SYSCTL] Error : kern.proc.pathname is not approved"): auf FW 12
     * verweigert Sony den Pfad JEDES Prozesses, und jede Abfrage schreibt 4 Zeilen ins Kernel-Protokoll. Im App-Betrieb fragt der Hauptteil
     * jede Sekunde nach der App (app_prozess) - gemessen 722 solche Meldungen in 10 s bei 92 Prozessen; das Protokoll war für andere Programme
     * unbrauchbar. Klappt in einem Durchgang keine einzige Abfrage, wird ab dann nicht mehr gefragt (die App wird über Name und Titel-Nummer
     * erkannt, app_fn; die Helfer über den Namen, helfer_fn). Wo Sony den Pfad liefert (andere Firmware), bleibt alles wie bisher. */
    static int pfad_aus = 0;
    int erg = 0, versucht = 0, geklappt = 0;
    for (size_t p = 0; p + sizeof(struct kinfo_proc) <= n && !erg; ) {
        struct kinfo_proc *ki = (struct kinfo_proc *)(b + p);
        if (ki->ki_structsize <= 0 || p + (size_t)ki->ki_structsize > n) break;
        p += (size_t)ki->ki_structsize;
        char pfad[512] = ""; size_t pl = sizeof pfad - 1;
        if (!pfad_aus) {
            int mp[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, (int)ki->ki_pid };
            versucht++;
            if (sysctl(mp, 4, pfad, &pl, NULL, 0) != 0) pfad[0] = 0; else { pfad[pl < sizeof pfad ? pl : sizeof pfad - 1] = 0; geklappt++; }
            /* PS5-Test 07.12.2026 12:17: der erste Durchgang fragte noch jeden Prozess (95 Meldungen beim Start) - schon nach 8 Fehlschlägen aufhören */
            if (versucht >= 8 && geklappt == 0) pfad_aus = 1;
        }
        erg = fn(ki, pfad, ctx);
    }
    if (versucht >= 8 && geklappt == 0) pfad_aus = 1;
    free(b);
    return erg;
}
typedef struct { char *name; size_t n; } helfer_ctx;
static int helfer_fn(const struct kinfo_proc *ki, const char *pfad, void *x)
{
    helfer_ctx *c = x;
    char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
    const char *bn = strrchr(pfad, '/'); bn = bn ? bn + 1 : pfad;
    static const char *const H[2] = { "kstuff", "shadowmount" };
    for (int i = 0; i < 2; i++) {
        size_t l = strlen(H[i]);
        if (!strncasecmp(nm, H[i], l) || !strncasecmp(bn, H[i], l)) { if (c->n) snprintf(c->name, c->n, "%s", i ? "ShadowMount" : "kstuff"); return 1; }
    }
    return 0;
}
int app_helfer(char *name, size_t n)
{
    if (n) name[0] = 0;
    helfer_ctx c = { name, n };
    int r = prozesse(helfer_fn, &c);
    return r < 0 ? -1 : r;
}
int sceKernelGetAppInfo(pid_t pid, void *info);   /* wie SDK samples/ps */
/* Titel-Nummer einer laufenden App (z. B. "PSCL00001"), 1 = gefunden. PS5-Test 25.11.2026: der Aufbau aus dem SDK-Beispiel stimmt nicht
 * genau (dort fehlten 4 Zeichen) - deshalb im Ergebnis nach dem Muster AAAA00000 suchen statt an fester Stelle zu lesen */
static int app_titel(int pid, char *t, size_t n)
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
static int app_fn(const struct kinfo_proc *ki, const char *pfad, void *x)
{
    const char *id = x ? (const char *)x : APP_ID;   /* NEU 1.8: auch die Oberfläche der ELF (PSCL00002) */
    /* PS5-Test 25.11.2026: der Pfad der laufenden App ist für uns nicht lesbar (leer), ihr Name ist nur "eboot.bin" - wie bei jedem
     * Spiel. Welche App es ist, sagt Sony über die Titel-Nummer (sceKernelGetAppInfo, wie im SDK-Beispiel samples/ps) */
    size_t l = strlen(pfad);
    if (l >= 10 && !strcmp(pfad + l - 10, "/eboot.bin") && strstr(pfad, id)) return (int)ki->ki_pid;
    char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
    if (strcmp(nm, "eboot.bin") && strcmp(nm, "ps5cleanup_ui") && strcmp(nm, "ps5cleanup_app")) return 0;   /* NEU 1.8: die Oberfläche der ELF benennt sich so (ps5app_sdl.c) */
    char tid[16]; return app_titel(ki->ki_pid, tid, sizeof tid) && !strcmp(tid, id) ? (int)ki->ki_pid : 0;
}
typedef struct { char *aus; size_t n, g; int anz; } eboot_ctx;
static int eboot_fn(const struct kinfo_proc *ki, const char *pfad, void *x)
{
    eboot_ctx *c = x;
    char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
    /* PS5-Test 25.11.2026: der Pfad der laufenden App endet nicht auf eboot.bin (oder ist nicht lesbar) - deshalb Name ODER Pfad */
    if (!strstr(nm, "eboot") && strcmp(nm, "ps5cleanup_app") && !strstr(pfad, "eboot") && !strstr(nm, APP_ID) && !strstr(pfad, APP_ID)) return 0;
    char tid[16]; app_titel(ki->ki_pid, tid, sizeof tid);
    if (c->g < c->n) { int w = snprintf(c->aus + c->g, c->n - c->g, "%s%d %s %s [%.120s]", c->anz ? "; " : "", (int)ki->ki_pid, nm, tid[0] ? tid : "-", pfad); if (w > 0) c->g += (size_t)w; if (c->g > c->n) c->g = c->n; }
    c->anz++;
    return 0;
}
int app_eboot_pfade(char *aus, size_t n)
{
    if (n) aus[0] = 0;
    eboot_ctx c = { aus, n, 0, 0 };
    return prozesse(eboot_fn, &c) < 0 ? -1 : c.anz;
}
int app_prozess_von(const char *id)
{
    int r = prozesse(app_fn, (void *)id);
    return r < 0 ? -2 : r > 0 ? r : -1;
}
int app_prozess(void) { return app_prozess_von(APP_ID); }
/* NEU 1.9 (Konsolentest .102 18.12.2026 12:38: ELF 3 s nach kstuff gestartet - kstuff schrieb noch seinen FPKG-Patch, Sonys App-Wechsel
 * zur Oberfläche hing, Kernel-Absturz a53mm_switch_app; 12:42 nach fertigem kstuff derselbe Start ohne Fehler) */
typedef struct { long start; } ks_ctx;
static int ks_fn(const struct kinfo_proc *ki, const char *pfad, void *x)
{
    (void)pfad;
    char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
    if (strncasecmp(nm, "kstuff", 6)) return 0;
    ((ks_ctx *)x)->start = (long)ki->ki_start.tv_sec; return 1;
}
int app_kstuff_alter(void)
{
    ks_ctx c = { 0 };
    if (prozesse(ks_fn, &c) <= 0 || c.start <= 0) return -1;
    struct timeval jetzt; if (gettimeofday(&jetzt, NULL) != 0) return -1;
    long a = (long)jetzt.tv_sec - c.start;
    return a >= 0 && a < 100000 ? (int)a : -1;   /* unplausible Uhr: nicht warten */
}

/* NEU 2.0 (B16): ShadowMount(+) trägt eine nach /data/homebrew geschriebene App als Kachel ein - ohne es entstünde keine Kachel */
static int sm_fn(const struct kinfo_proc *ki, const char *pfad, void *x)
{
    (void)x;
    char nm[sizeof ki->ki_comm + 1]; memcpy(nm, ki->ki_comm, sizeof ki->ki_comm); nm[sizeof ki->ki_comm] = 0;
    const char *bn = strrchr(pfad, '/'); bn = bn ? bn + 1 : pfad;
    return !strncasecmp(nm, "shadowmount", 11) || !strncasecmp(bn, "shadowmount", 11);
}
int app_sm_laeuft(void) { int r = prozesse(sm_fn, NULL); return r < 0 ? -1 : r > 0; }
/* NEU 2.0 (B16): wie ein Druck auf die Kachel (sceLncUtilLaunchApp - so holt auch start_hbldr.c die Oberfläche nach vorne) */
typedef struct { uint32_t size; int32_t user_id; uint32_t app_opt; uint64_t crash_report; uint32_t check_flag; } b16_lnc_ctx;
int sceLncUtilInitialize(void);
int sceLncUtilLaunchApp(const char *tid, const char **argv, b16_lnc_ctx *c);
int sceUserServiceGetForegroundUser(uint32_t *u);
int app_oeffnen(void)
{
    uint32_t u = 0; (void)sceUserServiceGetForegroundUser(&u);
    sceLncUtilInitialize();
    b16_lnc_ctx c = { sizeof c, (int32_t)u, 0, 0, 0 };
    return sceLncUtilLaunchApp(APP_ID, NULL, &c);
}

#endif

#ifndef SIMULATION
/* ---- schreiben: erst unter neuem Namen, dann umbenennen (eine halbe Datei bleibt nie stehen) */
static int datei_schreiben(const char *ziel, const unsigned char *d, size_t len, mode_t recht)
{
    char tmp[256]; snprintf(tmp, sizeof tmp, "%s.neu", ziel);
    unlink(tmp);
    int fd = open(tmp, O_CREAT | O_TRUNC | O_WRONLY | O_NOFOLLOW, 0644);
    if (fd < 0) return -1;
    size_t ges = 0;
    while (ges < len) {
        ssize_t w = write(fd, d + ges, len - ges);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) { close(fd); unlink(tmp); return -1; }
        ges += (size_t)w;
    }
    if (close(fd)) { unlink(tmp); return -1; }
    if (chmod(tmp, recht)) { unlink(tmp); return -1; }
    if (rename(tmp, ziel)) { unlink(tmp); return -1; }
    off_t g = 0;
    return ist_datei(ziel, &g) && (size_t)g == len ? 0 : -1;
}
static int ordner_anlegen(const char *p)   /* Codex-Prüfung 530: Rechte nur an selbst angelegten Ordnern setzen */
{
    if (ist_ordner(p)) return 0;
    if (mkdir(p, 0777) && errno != EEXIST) return -1;
    if (!ist_ordner(p)) return -1;
    chmod(p, 0777);
    return 0;
}
#endif
#if !defined(SIMULATION) && defined(APP_EBOOT)
static int app_dateien_schreiben_mit(char *t, size_t n, const unsigned char *eb, size_t en, const unsigned char *lb, size_t ln);
#endif
int app_dateien_schreiben(char *t, size_t n)
{
#if defined(SIMULATION) || !defined(APP_EBOOT)
    snprintf(t, n, "%s", SWT("Diese Testfassung installiert nichts.", "This test version does not install anything."));
    return -1;
#else
    /* fremder Ordner mit derselben Kennung: nie anfassen. NEU 1.4 (Codex-Prüfung 529/530): ohne eigene Markierung gar nicht - auch
     * kein leerer Ordner, keine Verknüpfung, keine Datei an dieser Stelle */
    if (app_ordner_da() && !ordner_eigen()) {
        snprintf(t, n, SWT("%s gibt es schon und gehört nicht zu PS5 Cleanup - nichts verändert.", "%s already exists and does not belong to PS5 Cleanup - nothing changed."), APP_ORDNER);
        return -1;
    }
    /* NEU 2.0: erst auspacken - geht das nicht, ist an der App noch nichts verändert */
    size_t en = 0, ln = 0; int gp = 0;
    unsigned char *eb = gp_auspacken(app_eboot, (size_t)(app_eboot_ende - app_eboot), &en, &gp);
    unsigned char *lb = eb ? gp_auspacken(app_libc, (size_t)(app_libc_ende - app_libc), &ln, &gp) : NULL;
    if (!eb || !lb) {
        free(eb); free(lb);
        snprintf(t, n, "%s", gp == 1 ? SWT("zu wenig Speicher - nichts verändert.", "not enough memory - nothing changed.")
                                     : SWT("diese Datei ist beschädigt, bitte PS5 Cleanup noch einmal herunterladen - nichts verändert.", "this file is damaged, please download PS5 Cleanup again - nothing changed."));
        return -1;
    }
    const int r = app_dateien_schreiben_mit(t, n, eb, en, lb, ln);
    free(eb); free(lb);
    return r;
#endif
}
#if !defined(SIMULATION) && defined(APP_EBOOT)
static int app_dateien_schreiben_mit(char *t, size_t n, const unsigned char *eb, size_t en, const unsigned char *lb, size_t ln)
{
    int neu_angelegt = !app_ordner_da();
    if (ordner_anlegen(SO_WURZEL "/data/homebrew") || ordner_anlegen(APP_ORDNER)) {   /* SO_WURZEL: PC-Test (test/start/lauf_app_update.sh) */
        snprintf(t, n, SWT("Ordner %s ließ sich nicht anlegen (%s).", "Could not create the folder %s (%s)."), APP_ORDNER, strerror(errno));
        return -1;
    }
    /* zuerst "Installation begonnen" - scheitert danach etwas, gehört der Rest weiter uns (neuer Versuch, Deinstallation) */
    if (datei_schreiben(APP_MARKE_NEU, (const unsigned char *)APP_MARKE_NEU_TEXT, sizeof APP_MARKE_NEU_TEXT - 1, 0644)) {
        int e = errno;
        if (neu_angelegt) rmdir(APP_ORDNER);   /* eben selbst angelegt und noch leer: wieder weg (rmdir nur, wenn leer) */
        snprintf(t, n, SWT("Markierung ließ sich nicht schreiben (%s).", "Could not write the marker (%s)."), strerror(e));
        return -1;
    }
    if (ordner_anlegen(APP_ORDNER "/sce_sys") || ordner_anlegen(APP_ORDNER "/sce_module")) {   /* lstat: eine Verknüpfung statt Ordner scheitert hier */
        snprintf(t, n, SWT("Ordner in %s ließen sich nicht anlegen (%s).", "Could not create the folders in %s (%s)."), APP_ORDNER, strerror(errno));
        return -1;
    }
    struct { const char *p; const unsigned char *a, *e; mode_t r; } D[4] = {
        { APP_LIBC_P, lb, lb + ln, 0777 }, { APP_PARAM_P, app_param, app_param_ende, 0666 },
        { APP_ICON_P, app_icon, app_icon_ende, 0666 }, { APP_EBOOT_P, eb, eb + en, 0777 } };
    for (int i = 0; i < 4; i++)
        if (datei_schreiben(D[i].p, D[i].a, (size_t)(D[i].e - D[i].a), D[i].r)) {
            snprintf(t, n, SWT("%s ließ sich nicht schreiben (%s).", "Could not write %s (%s)."), D[i].p, strerror(errno));
            return -1;
        }
    if (datei_schreiben(APP_MARKE, (const unsigned char *)APP_MARKE_TEXT, sizeof APP_MARKE_TEXT - 1, 0644)) {
        snprintf(t, n, SWT("Markierung ließ sich nicht schreiben (%s).", "Could not write the marker (%s)."), strerror(errno));
        return -1;
    }
    unlink(APP_MARKE_NEU);   /* fertig - ab hier zählt die Markierung */
    /* NEU 1.7 (Punkt 5, Konsole 07.12.2026: nach dem Update auf 1.6 zeigte Sony weiter 01.005.000): Sony zeigt Version und Bild aus seiner
     * Kopie in /user/appmeta/PSCL00001 (angelegt, als die Kachel eingetragen wurde). Die eigene param.json und icon0.png kommen auch
     * dorthin - nur wenn es den Ordner schon gibt (echter Ordner, keine Verknüpfung), nie anlegen, nichts anderes darin anfassen. Wie
     * ShadowMount und andere Homebrews, die beim Eintragen sce_sys nach /user/appmeta kopieren. Klappt es nicht, bleibt nur die Anzeige alt. */
    {
        struct stat ms;
        if (lstat(APP_META, &ms) == 0 && S_ISDIR(ms.st_mode)) {
            int a = datei_schreiben(APP_META "/param.json", app_param, (size_t)(app_param_ende - app_param), 0666);
            int b = datei_schreiben(APP_META "/icon0.png", app_icon, (size_t)(app_icon_ende - app_icon), 0666);
            klog_printf("PS5 Cleanup: Sonys Anzeige der App erneuert (%s) -> param.json %s, icon0.png %s\n", APP_META, a ? "nicht geklappt" : "ok", b ? "nicht geklappt" : "ok");
        }
    }
    klog_printf("PS5 Cleanup: App nach %s geschrieben (%s)\n", APP_ORDNER, APP_KENNUNG);
    t[0] = 0;
    return 1;
}
#endif
int app_dateien_entfernen(char *t, size_t n)
{
    t[0] = 0;
    if (!ist_ordner(APP_ORDNER)) return 0;
    if (!ordner_eigen()) { snprintf(t, n, SWT("%s gehört nicht eindeutig zu PS5 Cleanup - nicht angefasst", "%s does not clearly belong to PS5 Cleanup - not touched"), APP_ORDNER); return -1; }
#ifdef SIMULATION
    snprintf(t, n, "%s", SWT("Simulation - nichts entfernt", "simulation - nothing removed"));
    return -1;
#else
    /* NEU 1.4 (Codex-Prüfung 529): in sce_module/sce_sys nur, wenn es echte Ordner sind - nie durch eine Verknüpfung hindurch */
    int mod = ist_ordner(APP_ORDNER "/sce_module"), sys = ist_ordner(APP_ORDNER "/sce_sys");
    static const char *const D[] = { APP_EBOOT_P, APP_LIBC_P, APP_PARAM_P, APP_ICON_P,
                                     APP_ORDNER "/sce_sys/pic0.dds", APP_ORDNER "/sce_sys/pic1.dds",   /* NEU 1.4: Hintergrundbilder der Kachel */
                                     APP_EBOOT_P ".neu", APP_LIBC_P ".neu", APP_PARAM_P ".neu", APP_ICON_P ".neu", APP_MARKE ".neu", APP_MARKE,
                                     APP_MARKE_NEU ".neu", APP_MARKE_NEU, APP_ORDNER "/.ps5cleanup_deinst" };   /* 1.4: Marke "wird deinstalliert" (app.c) */
    for (size_t i = 0; i < sizeof D / sizeof D[0]; i++) {
        if (strstr(D[i], "/sce_module/") && !mod) continue;
        if (strstr(D[i], "/sce_sys/") && !sys) continue;
        struct stat s; if (lstat(D[i], &s) == 0 && !S_ISDIR(s.st_mode)) unlink(D[i]);
    }
    /* NEU 1.4-2.0: die mitgebrachte ELF (ps5cleanup*.elf, mit der die App PS5 Cleanup selbst startet) - nur gewöhnliche Dateien
     * direkt im eigenen Ordner, nie durch eine Verknüpfung */
    {   DIR *d = opendir(APP_ORDNER);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                const char *nm = e->d_name; size_t l = strlen(nm);
                if (l < 14 || strncasecmp(nm, "ps5cleanup", 10) || strcasecmp(nm + l - 4, ".elf")) continue;
                char p[300]; if (snprintf(p, sizeof p, "%s/%s", APP_ORDNER, nm) >= (int)sizeof p) continue;
                struct stat s; if (lstat(p, &s) == 0 && S_ISREG(s.st_mode)) unlink(p);
            }
            closedir(d);
        }
    }
    if (mod) rmdir(APP_ORDNER "/sce_module");
    if (sys) rmdir(APP_ORDNER "/sce_sys");
    rmdir(APP_ORDNER);   /* rmdir: nur leere Ordner */
    if (ist_ordner(APP_ORDNER)) {
        snprintf(t, n, SWT("%s ist nicht leer - der Rest bleibt (nicht von PS5 Cleanup)", "%s is not empty - the rest stays (not from PS5 Cleanup)"), APP_ORDNER);
        klog_printf("PS5 Cleanup: App-Ordner %s nicht leer - Rest bleibt\n", APP_ORDNER);
        return -1;
    }
    klog_printf("PS5 Cleanup: App-Ordner %s entfernt\n", APP_ORDNER);
    return 1;
#endif
}
/* NEU 1.4 (da_Chris86 23.11.2026): kopiert der Nutzer die App per FTP, haben die Dateien kein Start-Recht (0666) - die Konsole meldet dann
 * CE-107750-0. Die ELF setzt es selbst, aber nur im eigenen Ordner (Markierung da) und nur an unseren Dateien. Rückgabe: Anzahl geänderter Einträge */
int app_startrecht_setzen(void)
{
#ifdef SIMULATION
    return 0;
#else
    if (!app_ist_da()) return 0;
    static const char *const D[] = { APP_ORDNER, APP_ORDNER "/sce_sys", APP_ORDNER "/sce_module" };
    static const char *const F[] = { APP_EBOOT_P, APP_LIBC_P, APP_PARAM_P, APP_ICON_P, APP_ORDNER "/sce_sys/pic0.dds", APP_ORDNER "/sce_sys/pic1.dds" };
    int n = 0;
    /* Codex-Prüfung 534: erst die Ordner - ist einer davon eine Verknüpfung, hört alles auf (sonst würde eine fremde Datei geändert);
     * geändert wird nur über das geöffnete Ziel (O_NOFOLLOW + fchmod), nicht über den Pfad */
    for (size_t i = 0; i < sizeof D / sizeof D[0]; i++) {
        struct stat s;
        if (lstat(D[i], &s)) { if (i == 0) return 0; continue; }
        if (!S_ISDIR(s.st_mode)) return n;
        int fd = open(D[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (fd < 0) return n;
        if ((s.st_mode & 0777) != 0777 && fchmod(fd, 0777) == 0) n++;
        close(fd);
    }
    for (size_t i = 0; i < sizeof F / sizeof F[0]; i++) {
        int fd = open(F[i], O_RDONLY | O_NOFOLLOW);
        if (fd < 0) continue;
        struct stat s;
        if (!fstat(fd, &s) && S_ISREG(s.st_mode) && (s.st_mode & 0777) != 0777 && fchmod(fd, 0777) == 0) n++;
        close(fd);
    }
    if (n) klog_printf("PS5 Cleanup: Start-Recht an %d Einträgen der App gesetzt\n", n);
    return n;
#endif
}
