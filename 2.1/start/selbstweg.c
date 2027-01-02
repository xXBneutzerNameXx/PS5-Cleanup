/* PS5 Cleanup - abschließende Selbstentfernung durch den Hintergrundteil - siehe selbstweg.h
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Sonys Dienst: dieselben Aufrufe und Zeitgrenzen wie in app/plattform_ps5.c (Initialisierung 10 s, Statusabfrage 5 s,
 * Deinstallation 30 s, Abschluss höchstens 60 s), jeder Aufruf in einem eigenen Faden (Codex-Hinweis 29.10.2026 22:11).
 * sceAppInstUtilAppExists schreibt nur EIN Byte (PS5-Test 29.10.2026 22:29) - ausgewertet wird das unterste Byte.
 * Die Simulations-Fassung (-DSIMULATION) enthält keinen einzigen löschenden Aufruf.
 */
#include "selbstweg.h"
#include "sw_protokoll.h"
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <ps5/klog.h>
#ifndef SIMULATION
#include <fcntl.h>
#include <dirent.h>
#include "startordner.h"   /* nur die echte Fassung: Simulation ohne jeden löschenden Aufruf */
#include "app_kachel.h"   /* NEU 1.4: die App mit eigener Kachel */
#endif
#ifndef SO_WURZEL
#define SO_WURZEL ""
#endif

#ifdef SIMULATION
__attribute__((weak)) int SW_EN = 0;   /* NEU 1.1: Sprache der Meldungen - die echte Fassung hat sie aus startordner.h */
#endif
#define SW_APP      SO_WURZEL "/user/app/" SW_KACHEL_ID
#define SW_MARKE    SW_APP "/.ps5cleanup_kachel"
#define SW_MARKE_TEXT "PS5CLEANUP-KACHEL\n"
#define SW_APPMETA  SO_WURZEL "/user/appmeta/" SW_KACHEL_ID
#define SW_SYSMETA  SO_WURZEL "/system_data/priv/appmeta/" SW_KACHEL_ID

/* NEU 1.0.7: Protokoll auf dem USB-Stick - der einzige schreibende Aufruf liegt in sw_protokoll.c (eigene Bau-Prüfung) */
int selbstweg_protokoll_setzen(const char *pfad, size_t n) { return sw_protokoll_setzen(pfad, n); }
void selbstweg_log(const char *fmt, ...)
{
    char t[900];
    va_list v; va_start(v, fmt); vsnprintf(t, sizeof t, fmt, v); va_end(v);
    klog_printf("PS5 Cleanup Selbstentfernung: %s\n", t);
    sw_protokoll_zeile(t);   /* Simulation: tut nichts */
}
#ifndef SIMULATION   /* 1.0.8: sw_warte/sw_da braucht nur die echte Fassung (die Simulation meldete sie als unbenutzt) */
static void sw_warte(int ms) { struct timespec z = { ms / 1000, (long)(ms % 1000) * 1000000L }; nanosleep(&z, NULL); }
/* 1 = da oder nicht feststellbar (vorsichtig), 0 = nachweislich nicht da (ENOENT) - Review 30.10.2026 */
static int sw_da(const char *p) { struct stat st; return lstat(p, &st) == 0 || errno != ENOENT; }

int sceAppInstUtilInitialize(void);
int sceAppInstUtilAppUnInstall(const char *title_id);
int sceAppInstUtilAppExists(const char *title_id, int *exists);

typedef struct { int art; volatile int fertig; int e; int da; } sw_auftrag;   /* art: 0 Init, 1 eingetragen?, 2 Deinstallation */
static void *sw_faden(void *x)
{
    sw_auftrag *a = x;
    if (a->art == 0) a->e = sceAppInstUtilInitialize();
    else if (a->art == 1) { int d = -1; a->e = sceAppInstUtilAppExists(SW_KACHEL_ID, &d); a->da = d; }
    else a->e = sceAppInstUtilAppUnInstall(SW_KACHEL_ID);
    a->fertig = 1;
    return NULL;
}
static int sw_gestoert = 0;
/* 1 = Antwort (*e, *da), 0 = keine Antwort in ms (der Faden bleibt zurück, Sonys Dienst wird danach nicht mehr benutzt) */
static int sw_rufe(int art, int ms, int *e, int *da)
{
    if (sw_gestoert) return 0;
    sw_auftrag *au = calloc(1, sizeof *au);
    if (!au) { *e = -1; return 1; }
    au->art = art;
    pthread_t th;
    if (pthread_create(&th, NULL, sw_faden, au)) { free(au); *e = -1; return 1; }
    pthread_detach(th);
    for (int i = 0; i < ms / 100 && !au->fertig; i++) sw_warte(100);
    if (!au->fertig) { sw_gestoert = 1; selbstweg_log("Sony-Aufruf %d - keine Antwort nach %d ms", art, ms); return 0; }
    *e = au->e; if (da) *da = au->da; free(au);
    return 1;
}
/* 1 = eingetragen, 0 = nicht eingetragen, -1 = nicht prüfbar, -2 = keine Antwort */
static int sw_eingetragen(void) { int e = 0, d = -1; if (!sw_rufe(1, 5000, &e, &d)) return -2; if (e) return -1; int b = d & 0xFF; return b == 1 ? 1 : (b == 0 ? 0 : -1); }

/* 1 = eindeutig die eigene Kachel (Ordner + Markierung mit genau diesem Inhalt) */
static int sw_eigene_kachel(void)
{
    struct stat st;
    if (lstat(SW_APP, &st) || !S_ISDIR(st.st_mode)) return 0;
    if (lstat(SW_MARKE, &st) || !S_ISREG(st.st_mode) || st.st_size != (off_t)(sizeof SW_MARKE_TEXT - 1)) return 0;
    char p[32] = {0};
    int fd = open(SW_MARKE, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    ssize_t n = read(fd, p, sizeof p - 1); close(fd);
    return n == (ssize_t)(sizeof SW_MARKE_TEXT - 1) && !memcmp(p, SW_MARKE_TEXT, (size_t)n);
}

#ifndef SW_WIEDERHOLUNG_S
#define SW_WIEDERHOLUNG_S 60   /* NEU 01.11.2026: Wartezeit je Sony-Auftrag in Sekunden (PC-Test: kürzer) */
#endif
#ifndef SW_REST_WARTEN_S
#define SW_REST_WARTEN_S 60    /* App-Ordner und Kachel-Infos nach dem Austragen: gemeinsam höchstens so lange (PC-Test: kürzer) */
#endif
/* NEU 1.1 (Codex-Prüfung 323/324): Kachel-Infos, die nach der Kachel noch da sind - 1 = ja (Ordner in g) */
static int sw_kachel_reste(char *g, size_t gl)
{
    int am = sw_da(SW_APPMETA), sm = sw_da(SW_SYSMETA);
    if (!am && !sm) return 0;
    snprintf(g, gl, "%s%s%s", am ? SW_APPMETA : "", am && sm ? ", " : "", sm ? SW_SYSMETA : "");
    selbstweg_log("Kachel aus dem Menü; Rest bleibt: %s", g);
    return 1;
}
/* Sony-Deinstallation von PSCL00001 mit Wiederholung und Prüfung (aus selbstweg_kachel, NEU 1.4 auch für die App) */
static int sw_web_modus = 0;
static int sw_ausgetragen = 0;   /* NEU 1.4 (Codex-Prüfung 536): 1 = in diesem Lauf hat Sony die Kachel ausgetragen (geprüft) */   /* NEU 1.4 (Codex-Prüfung 534): 1 = die eigene Web-Kachel wird ausgetragen (Übergabe an die App) */
static int sw_austragen(char *g, size_t gl)
{
    int e = 0;
    /* NEU 1.0.7 (PS5-Test 01.11.2026: PS5Upload brauchte 2 Sony-Aufträge; Entscheidung Claude, von da_Chris86 übertragen 07:45):
     * nimmt Sony an und die Kachel ist danach noch eingetragen, denselben Auftrag wiederholen - höchstens 3 insgesamt, je bis
     * SW_WIEDERHOLUNG_S Sekunden warten. Gelöscht wird weiter nur über Sony; bleibt sie eingetragen, bleibt alles stehen. */
    int jetzt = 1, s = 0;
    for (int versuch = 1; versuch <= 3 && jetzt == 1; versuch++) {
        /* NEU 1.4 (Codex-Prüfung 534): trägt ShadowMount nach dem Austragen die echte App unter derselben Kennung ein, ist die Web-Markierung weg -
         * dann nie ein zweites Mal austragen (das würde die App-Kachel entfernen) */
        if (versuch > 1 && sw_web_modus && !sw_eigene_kachel()) { selbstweg_log("Kachel %s - Web-Kachel ist weg, die App-Kachel steht schon - kein weiterer Auftrag", SW_KACHEL_ID); return 1; }
        if (versuch > 1) selbstweg_log("Kachel %s - Sony hat angenommen, sie ist aber noch eingetragen - Versuch %d von 3", SW_KACHEL_ID, versuch);
        if (!sw_rufe(2, 30000, &e, NULL)) { snprintf(g, gl, SWT("Sony antwortet nicht (Deinstallation, 30 s)", "Sony does not respond (uninstall, 30 s)")); return -1; }
        selbstweg_log("Sony-Deinstallation %s -> 0x%08X (Versuch %d)", SW_KACHEL_ID, (unsigned)e, versuch);
        if (e && versuch > 1) { snprintf(g, gl, SWT("Sony hat den 1. Auftrag angenommen, den %d. abgelehnt (0x%08X) - die Kachel ist noch eingetragen", "Sony accepted the 1st request, refused request %d (0x%08X) - the tile is still registered"), versuch, (unsigned)e); return -1; }
        if (e) { snprintf(g, gl, SWT("Entfernung unvollständig - Sony hat abgelehnt (0x%08X)", "Removal incomplete - Sony refused (0x%08X)"), (unsigned)e); return -1; }
        for (int i = 0; i < SW_WIEDERHOLUNG_S && (jetzt = sw_eingetragen()) == 1; i++, s++) sw_warte(1000);
    }
    int o = 0;                               /* App-Ordner und Kachel-Infos: gemeinsam höchstens 60 s (Review 30.10.2026) */
    for (; jetzt == 0 && o < SW_REST_WARTEN_S && (sw_da(SW_APP) || sw_da(SW_APPMETA) || sw_da(SW_SYSMETA)); o++) sw_warte(1000);   /* 01.11.2026: nur wenn ausgetragen */
    int ordner_nach = sw_da(SW_APP), am = sw_da(SW_APPMETA), sm = sw_da(SW_SYSMETA);
    selbstweg_log("Kachel %s - nachher: eingetragen=%d (nach %d s), Ordner %s (nach %d s), appmeta %s, Systemdaten-appmeta %s",
                  SW_KACHEL_ID, jetzt, s, ordner_nach ? "NOCH DA" : "weg", o, am ? "NOCH DA" : "weg", sm ? "NOCH DA" : "weg");
    if (jetzt == 0) sw_ausgetragen = 1;
    if (jetzt == 1) { snprintf(g, gl, SWT("Sony hat angenommen, die Kachel ist nach 3 Versuchen aber noch eingetragen", "Sony accepted, but the tile is still registered after 3 attempts")); return -1; }
    if (jetzt < 0) { snprintf(g, gl, SWT("Sony hat angenommen, ob die Kachel ausgetragen ist, ließ sich nicht prüfen", "Sony accepted, but could not check whether the tile was removed")); return -1; }
    /* da_Chris86 29.10.2026: bloßes Dateilöschen ist keine Deinstallation - Reste werden gemeldet, nicht selbst gelöscht.
     * Review 30.10.2026: Ist die Kachel ausgetragen und ihr App-Ordner weg, ist sie aus dem Menü - übrige Kachel-Infos nur protokollieren. */
    if (ordner_nach) { snprintf(g, gl, SWT("Kachel ausgetragen, aber Sony hat %s nach 60 s noch nicht gelöscht", "Tile removed from the list, but Sony has not deleted %s after 60 s"), SW_APP); return -1; }
    /* NEU 1.1 (Codex-Prüfung 323, da_Chris86 15.11.2026 07:48 Punkt 1): bleiben Kachel-Infos, steht das auch in der Meldung - nicht nur im Protokoll */
    if ((am || sm) && sw_kachel_reste(g, gl)) return 2;
    return 1;
}
/* NEU 1.4: die App mit eigener Kachel - erst ihre eigenen Dateien in /data/homebrew/PSCL00001 (sonst trägt ShadowMount/kstuff sie
 * gleich wieder ein), dann die Kachel über Sony austragen. 1 = entfernt (geprüft), 0 = war nicht da, -1 = nicht ganz (Grund in g), 2 = wie oben */
/* NEU 1.4 (Codex-Prüfung 529): gehört die eingetragene Kachel PSCL00001 zu unserer App? Belegt nur durch die Kachel selbst:
 * ShadowMounts Verweis mount.lnk auf unseren Ordner, unsere Kennung in ihrer param.json (Sony kopiert sie beim Eintragen) oder die
 * Markierung der alten Web-Kachel. Ordner der Kachel fehlt: nichts zu prüfen (-> 1). 0 = nicht eindeutig unsere. */
static int sw_datei_hat(const char *p, const char *was, size_t max)
{
    struct stat st;
    if (lstat(p, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || (size_t)st.st_size > max) return 0;
    char *b = malloc((size_t)st.st_size + 1); if (!b) return 0;
    int fd = open(p, O_RDONLY | O_NOFOLLOW); ssize_t n = fd >= 0 ? read(fd, b, (size_t)st.st_size) : -1; if (fd >= 0) close(fd);
    int ja = 0;
    if (n > 0) { b[n] = 0; ja = strstr(b, was) != NULL; }
    free(b);
    return ja;
}
static int sw_app_kachel_unser(void)
{
    struct stat st;
    if (lstat(SW_APP, &st) || !S_ISDIR(st.st_mode)) return 0;   /* Codex-Prüfung 530: ohne Kachel-Ordner nicht belegt (wie selbstweg_kachel) */
    if (sw_eigene_kachel()) return 1;
    char l[300] = ""; int fd = open(SW_APP "/mount.lnk", O_RDONLY | O_NOFOLLOW);
    if (fd >= 0) {
        ssize_t n = read(fd, l, sizeof l - 1); close(fd);
        if (n > 0) { l[n] = 0; while (n > 0 && (l[n - 1] == '\n' || l[n - 1] == '\r' || l[n - 1] == 0)) l[--n] = 0;
                     if (!strcmp(l, "/data/homebrew/" APP_ID) || !strcmp(l, "/user/data/homebrew/" APP_ID)) return 1; }
    }
    return sw_datei_hat(SW_APP "/sce_sys/param.json", "PS5CLEANUP000001", 65536);
}
int selbstweg_kachel_da(void)
{
    int e = 0;
    if (!sw_rufe(0, 10000, &e, NULL)) return -2;
    if (e) return -1;
    return sw_eingetragen();
}
int selbstweg_app(char *g, size_t gl)
{
    g[0] = 0;
    char t[400] = "";
    int kachel_unser = sw_app_kachel_unser();
    selbstweg_log("App-Kachel %s - gehört zu unserer App: %s", SW_KACHEL_ID, kachel_unser ? "ja" : "nicht belegt (oder kein Kachel-Ordner)");
    int r = app_dateien_entfernen(t, sizeof t);
    selbstweg_log("App %s - eigene Dateien -> %d %s", APP_ORDNER, r, t);
    if (r < 0) { snprintf(g, gl, "%s", t); return -1; }
    int e = 0;
    if (!sw_rufe(0, 10000, &e, NULL)) { snprintf(g, gl, SWT("Sonys Dienst antwortet nicht (Initialisierung, 10 s)", "Sony's service does not respond (initialisation, 10 s)")); return -1; }
    int vorher = sw_eingetragen();
    selbstweg_log("App-Kachel %s - vorher eingetragen=%d", SW_KACHEL_ID, vorher);
    if (vorher == -2) { snprintf(g, gl, SWT("Sonys Statusabfrage antwortet nicht (5 s)", "Sony's status query does not respond (5 s)")); return -1; }
    if (vorher < 0) { snprintf(g, gl, SWT("ob die Kachel eingetragen ist, ließ sich nicht prüfen", "could not check whether the tile is registered")); return -1; }
    if (vorher == 0) {   /* keine Kachel eingetragen - der App-Ordner ist weg */
        if (sw_da(SW_APP)) {   /* Codex-Prüfung 530: Kachel-Ordner da, aber nicht eingetragen - Sony kann ihn nicht austragen, er bleibt */
            snprintf(g, gl, SWT("Kachel-Ordner %s ist da, aber nicht eingetragen - Sony kann ihn nicht austragen, er bleibt", "Tile folder %s exists but is not registered - Sony cannot remove it, it stays"), SW_APP);
            return -1;
        }
        return sw_kachel_reste(g, gl) ? 2 : (r > 0 ? 1 : 0);   /* Kachel-Infos melden (Codex-Prüfung 529) */
    }
    if (!kachel_unser) { snprintf(g, gl, SWT("Kachel %s zeigt nicht eindeutig auf die App von PS5 Cleanup - nicht angefasst", "Tile %s does not clearly point to the PS5 Cleanup app - not touched"), SW_KACHEL_ID); return -1; }
    return sw_austragen(g, gl);
}
int selbstweg_kachel(char *g, size_t gl)
{
    g[0] = 0;
    int ordner = sw_da(SW_APP), eigen = ordner && sw_eigene_kachel();
    selbstweg_log("Kachel %s - vorher: Ordner %s, Markierung %s", SW_KACHEL_ID, ordner ? "da" : "nicht da", eigen ? "eigene" : (ordner ? "FEHLT/fremd" : "-"));
    if (ordner && !eigen) { snprintf(g, gl, SWT("Kachel %s gehört nicht eindeutig zu PS5 Cleanup - nicht angefasst", "Tile %s does not clearly belong to PS5 Cleanup - not touched"), SW_KACHEL_ID); return -1; }
    int e = 0;
    if (!sw_rufe(0, 10000, &e, NULL)) { snprintf(g, gl, SWT("Sonys Dienst antwortet nicht (Initialisierung, 10 s)", "Sony's service does not respond (initialisation, 10 s)")); return -1; }
    selbstweg_log("Sony Initialisierung -> 0x%08X%s", (unsigned)e, e ? " (evtl. schon initialisiert - es geht weiter, die Statusabfrage entscheidet)" : "");
    /* Review 30.10.2026: im selben Prozess hat kachel_einrichten den Dienst evtl. schon initialisiert - ein zweiter Aufruf
     * kann einen Fehlercode liefern. Entscheidend ist, ob die Statusabfrage danach antwortet. */
    int vorher = sw_eingetragen();
    selbstweg_log("Kachel %s - vorher eingetragen=%d (1 ja, 0 nein, -1 nicht prüfbar, -2 keine Antwort)", SW_KACHEL_ID, vorher);
    if (vorher == -2) { snprintf(g, gl, SWT("Sonys Statusabfrage antwortet nicht (5 s)", "Sony's status query does not respond (5 s)")); return -1; }
    if (vorher < 0) { snprintf(g, gl, SWT("ob die Kachel eingetragen ist, ließ sich nicht prüfen", "could not check whether the tile is registered")); return -1; }
    if (vorher == 0 && !ordner) { selbstweg_log("Kachel %s - war nicht da", SW_KACHEL_ID); return sw_kachel_reste(g, gl) ? 2 : 0; }
    if (vorher == 0) {   /* Ordner da, aber nicht eingetragen: keine Kachel im Menü - Sony kann hier nichts austragen */
        snprintf(g, gl, SWT("Kachel-Ordner %s ist da, aber nicht eingetragen - Sony kann ihn nicht austragen, er bleibt", "Tile folder %s exists but is not registered - Sony cannot remove it, it stays"), SW_APP);
        return -1;
    }
    if (!ordner) { snprintf(g, gl, SWT("Kachel %s ist eingetragen, aber ihr Ordner fehlt - nicht eindeutig eigene, nicht angefasst", "Tile %s is registered but its folder is missing - not clearly ours, not touched"), SW_KACHEL_ID); return -1; }
    sw_web_modus = 1;
    int rw = sw_austragen(g, gl);
    sw_web_modus = 0;
    return rw;
}

/* Eigene Laufzeit-Einhängungen der beendeten App (/mnt/sandbox/PSCL00002_<Ziffern>...) zählen - nur lesen (getfsstat).
 * -1 = unbekannt (Liste nicht lesbar/unvollständig, /system_ex fehlt in der Liste). Nach Codex app_mount_ende.h (30.10.2026),
 * ohne das Beenden fremder oder eigener Apps. */
#ifndef SW_TEST_MOUNTS
#include <sys/mount.h>
static int sw_eigene_mounts(void)
{
    int n = getfsstat(NULL, 0, MNT_NOWAIT);
    if (n < 0 || n > 8160) return -1;
    int cap = n + 32;
    struct statfs *m = calloc((size_t)cap, sizeof *m);
    if (!m) return -1;
    int got = getfsstat(m, (long)((size_t)cap * sizeof *m), MNT_NOWAIT);
    if (got < 0 || got >= cap) { free(m); return -1; }
    static const char pre[] = "/mnt/sandbox/" SO_ID "_";
    int gefunden = 0, global = 0;
    for (int i = 0; i < got; i++) {
        const char *p = m[i].f_mntonname;
        if (!strcmp(p, "/system_ex")) global = 1;
        if (!strncmp(p, pre, sizeof pre - 1)) {
            const char *q = p + sizeof pre - 1; int z = 0;
            while (*q >= '0' && *q <= '9') { z++; q++; }
            if (z && (!*q || *q == '/')) gefunden++;
        }
    }
    free(m);
    return global ? gefunden : -1;
}
#else
int sw_eigene_mounts(void);   /* PC-Test */
#endif
/* PS5-Test Codex 29.10. 23:50: Schreibschutz zurückstellen scheiterte ("Operation already in progress"), solange Sony die
 * beendete App noch abbaute (EndAppMount kam erst danach). Darum vorher höchstens 60 s warten, bis ihre Einhängungen weg sind. */
static int sw_app_abbau_abwarten(void)
{
    int m = -1;
    for (int s = 0; s <= 60; s++) {
        m = sw_eigene_mounts();
        if (m == 0) { selbstweg_log("Laufzeit-Einhängungen der beendeten Oberfläche abgebaut (nach %d s)", s); return 1; }
        if (s % 10 == 0) selbstweg_log("warte auf den Abbau der beendeten Oberfläche: %d eigene Einhängungen (-1 = nicht feststellbar), %d s", m, s);
        sw_warte(1000);
    }
    selbstweg_log("Abbau der beendeten Oberfläche nach 60 s nicht bestätigt (%d) - es wird trotzdem versucht, Rückstellung mit Wiederholung", m);
    return 0;
}

/* NEU 1.4 (da_Chris86 26.11.2026 10:25/10:34: "Der Ordner soll im Zuge des Löschvorgangs schon verschwinden" - "es soll den Nutzer oder die
 * Löschfunktion nicht beeinträchtigen"; PS5-Test 26.11.2026 09:13: "Device busy" nach 31 Versuchen, der leere Ordner überstand den Neustart):
 * ShadowMount hängt beim Eintragen der App unseren App-Ordner als /system_ex/app/PSCL00001 ein (nullfs, debug.log 26.11.2026 10:58:15
 * "[LINK] nullfs mounted") und löst das erst, wenn die App wieder ausgetragen wird. Die vollständige Bereinigung hält ShadowMount vorher an -
 * dann löst es niemand, und rmdir scheitert, solange etwas eingehängt ist. Hier geschieht, was ShadowMount beim Austragen selbst getan hätte:
 * normales Aushängen (nie erzwungen, Flag 0),
 * nur an dieser einen Stelle, nur nullfs, nur mit unserem App-Ordner als Quelle und erst, wenn die App beendet ist (keine Sandbox mehr).
 * Wie bei den Kacheln beendeter Hilfsprogramme (app/plattform_ps5.c sony_einbindung_loesen). In der ELF (ohne App) ist dort nichts eingehängt.
 * 1 = ausgehängt, 0 = nichts eingehängt, -1 = bleibt eingehängt (Grund in g). */
#ifndef SW_TEST_MOUNTS
static int sw_einhaengung_suchen(const char *p, char *fs, size_t fsl, char *von, size_t vl, int *sandbox)
{
    *sandbox = 0; fs[0] = 0; von[0] = 0;
    int n = getfsstat(NULL, 0, MNT_NOWAIT);
    if (n < 0 || n > 8160) return -1;
    int cap = n + 32;
    struct statfs *m = calloc((size_t)cap, sizeof *m);
    if (!m) return -1;
    int got = getfsstat(m, (long)((size_t)cap * sizeof *m), MNT_NOWAIT);
    if (got < 0 || got >= cap) { free(m); return -1; }
    static const char pre[] = "/mnt/sandbox/" SW_KACHEL_ID "_";
    int treffer = 0;
    for (int i = 0; i < got; i++) {
        if (!strncmp(m[i].f_mntonname, pre, sizeof pre - 1)) (*sandbox)++;
        if (strcmp(m[i].f_mntonname, p)) continue;
        treffer++;
        snprintf(fs, fsl, "%s", m[i].f_fstypename); snprintf(von, vl, "%s", m[i].f_mntfromname);
    }
    free(m);
    return treffer;
}
static int sw_kachel_aushaengen(const char *p, char *g, size_t gl)
{
    char fs[32], von[256]; int sb = 0, t = -1;
    for (int s = 0; s <= 10; s++) {   /* die App ist beendet (Oberfläche weg) - ihre Sandbox baut die PS5 kurz danach ab */
        t = sw_einhaengung_suchen(p, fs, sizeof fs, von, sizeof von, &sb);
        if (t <= 0 || sb == 0) break;
        if (s == 10) break;
        sw_warte(1000);
    }
    if (t < 0) { snprintf(g, gl, SWT("Liste der Einhängungen nicht lesbar - %s bleibt", "Mount list not readable - %s stays"), p); return -1; }
    if (t == 0) return 0;
    if (t > 1 || strcmp(fs, "nullfs") || (strcmp(von, "/data/homebrew/" SW_KACHEL_ID) && strcmp(von, "/user/data/homebrew/" SW_KACHEL_ID))) {
        selbstweg_log("%s - Einhängung %s %s (%d) gehört nicht zu unserer App - nicht angefasst", p, fs, von, t);
        snprintf(g, gl, SWT("an %s ist fremdes eingehängt (%s %s) - bleibt", "something else is mounted at %s (%s %s) - stays"), p, fs, von); return -1;
    }
    if (sb) { snprintf(g, gl, SWT("die App läuft noch (Sandbox) - %s bleibt eingehängt", "the app is still running (sandbox) - %s stays mounted"), p); return -1; }
    int r = unmount(p, 0), fe = errno, v = 1;
    while (r && fe == EBUSY && v < 5) { sw_warte(1000); r = unmount(p, 0); fe = errno; v++; }
    selbstweg_log("Einhängung %s %s -> %s (unsere App, eingehängt von ShadowMount) aushängen -> %d%s%s (%d Versuch(e))",
                  fs, von, p, r, r ? " " : "", r ? strerror(fe) : "", v);
    if (r) { snprintf(g, gl, SWT("%s ließ sich nicht aushängen (%s)", "%s could not be unmounted (%s)"), p, strerror(fe)); return -1; }
    return 1;
}
#else
static int sw_kachel_aushaengen(const char *p, char *g, size_t gl) { (void)p; (void)g; (void)gl; return 0; }   /* PC-Test: nichts eingehängt */
#endif

/* NEU 1.4 (da_Chris86 25.11.2026: "Deinstallieren soll alles löschen"; PS5-Test 24.11.2026: nach der Deinstallation blieb der leere Ordner
 * /system_ex/app/PSCL00001): die PS5 legt beim Eintragen/Starten der Kachel unter ihrer Kennung einen eigenen Arbeitsordner in /system_ex an.
 * Er geht mit - aber nur, wenn er ein echter, LEERER Ordner ist (rmdir löscht nie Inhalt). 1 = entfernt, 0 = war nicht da / nichts zu tun,
 * -1 = nicht entfernt (Grund in g). Aufruf erst, wenn die Kachel ausgetragen ist. */
static int sw_kachel_leerordner(char *g, size_t gl)
{
    static const char p[] = SO_WURZEL "/system_ex/app/" SW_KACHEL_ID;
    struct stat st;
    if (!strcmp(SO_ID, SW_KACHEL_ID)) return 0;   /* Testfassung probe: das ist der Startordner selbst */
    if (lstat(p, &st)) {   /* Codex-Prüfung 535: nur "gibt es nicht" heißt erledigt - jeder andere Fehler ist ein Rest */
        if (errno == ENOENT) return 0;
        snprintf(g, gl, SWT("%s ließ sich nicht prüfen (%s) - bleibt", "%s could not be checked (%s) - stays"), p, strerror(errno)); return -1;
    }
    if (!S_ISDIR(st.st_mode)) { snprintf(g, gl, SWT("%s ist kein Ordner - nicht angefasst", "%s is not a folder - not touched"), p); return -1; }
    int n = 0;
    DIR *d = opendir(p);
    if (!d) { snprintf(g, gl, SWT("%s nicht lesbar - bleibt", "%s not readable - stays"), p); return -1; }
    for (struct dirent *e; (e = readdir(d)) != NULL; ) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) n++;
    closedir(d);
    if (n > 0) { selbstweg_log("%s - bleibt: nicht leer (%d Einträge)", p, n); snprintf(g, gl, SWT("%s ist nicht leer - bleibt", "%s is not empty - stays"), p); return -1; }
    int ro = so_ist_ro();
    if (ro < 0) { snprintf(g, gl, SWT("Einhängezustand von /system_ex unbekannt - %s bleibt", "Mount state of /system_ex unknown - %s stays"), p); return -1; }
    if (ro && so_umhaengen(0)) { snprintf(g, gl, SWT("/system_ex ließ sich nicht beschreibbar machen - %s bleibt", "/system_ex could not be made writable - %s stays"), p); return -1; }
    if (ro && so_ist_ro() != 0) { snprintf(g, gl, SWT("/system_ex ist in dieser Sitzung nicht mehr beschreibbar - %s bleibt", "/system_ex is no longer writable in this session - %s stays"), p); return -1; }
    if (sw_kachel_aushaengen(p, g, gl) < 0) return -1;   /* NEU 1.4 (26.11.2026): sonst "Device busy" - ohne die 30 s Warten */
    int r = rmdir(p);
    int fe = errno, versuche = 1;
    /* NEU 1.4 (PS5-Test da_Chris86 25.11.2026 21:17: "Device busy"): die PS5 gibt den Ordner der eben beendeten App erst kurz danach frei -
     * bis zu 30 s lang jede Sekunde erneut versuchen, statt den Rest stehen zu lassen */
    while (r && fe == EBUSY && versuche < 31) { sw_warte(1000); r = rmdir(p); fe = errno; versuche++; }
    selbstweg_log("Leerer Kachel-Arbeitsordner %s entfernen -> %d%s%s (%d Versuch(e))", p, r, r ? " " : "", r ? strerror(fe) : "", versuche);
    if (r) { snprintf(g, gl, SWT("%s ließ sich nicht entfernen (%s)", "%s could not be removed (%s)"), p, strerror(fe)); return -1; }
    return 1;
}

int selbstweg_startordner(char *g, size_t gl)
{
    g[0] = 0;
    int ro_vorher = so_ist_ro(), z = so_zustand();
    selbstweg_log("Startordner %s - vorher: Zustand %d (1 eigener, 0 nicht da, -1 fremd/unklar), /system_ex schreibgeschützt=%d", SO_DIR, z, ro_vorher);
    if (z == 0) return 0;
    if (z < 0) { snprintf(g, gl, SWT("%s gehört nicht eindeutig zu PS5 Cleanup - nichts gelöscht", "%s does not clearly belong to PS5 Cleanup - nothing deleted"), SO_DIR); return -1; }
    if (ro_vorher < 0) { snprintf(g, gl, SWT("Einhängezustand von /system_ex unbekannt - Startordner nicht gelöscht", "Mount state of /system_ex unknown - start folder not deleted")); return -1; }
    sw_app_abbau_abwarten();
    char t[300];
    int r = so_entfernen(t, sizeof t);      /* höchstens EIN Wechsel auf beschreibbar (PS5: einmal pro Einschalten) */
    selbstweg_log("Startordner entfernen -> %d %s (schreibgeschützt jetzt=%d)", r, t, so_ist_ro());
    if (r == -2) { snprintf(g, gl, "%s", t); return -2; }   /* bis 1.0.10 ohne Hinweis (da_Chris86 30.10.2026); seit 1.1 nennt die Meldung den Rest */
    int z_nach = so_zustand(), ro_nach = so_ist_ro();
    selbstweg_log("Startordner %s - nachher: Zustand %d, Ordner %s, /system_ex schreibgeschützt=%d", SO_DIR, z_nach, sw_da(SO_DIR) ? "NOCH DA" : "weg", ro_nach);
    if (r != 1 || z_nach != 0 || sw_da(SO_DIR)) { snprintf(g, gl, "%s", t[0] ? t : SWT("Startordner nicht ganz gelöscht", "Start folder not completely deleted")); return -1; }
    /* da_Chris86 14.11.2026 18:38: /system_ex bleibt bis zum Neustart beschreibbar (wie ShadowMountPlus) - kein Vergleich mit dem Zustand davor */
    return 1;
}

/* NEU 1.4 (da_Chris86 25.11.2026 06:06): ist PS5 Cleanup ganz entfernt, gehen auch seine Protokolle auf der Konsole mit (interne SSD und
 * M.2) - klappt die Entfernung nicht, bleiben sie zum Nachsehen. Nur echte Dateien mit genau unserem Namensmuster
 * ps5cleanup_protokoll_<Ziffern _ ->.txt; der Ordner nur, wenn er danach leer ist. USB-Laufwerke werden nie angefasst. */
static int sw_prot_name(const char *n)
{
    static const char vorn[] = "ps5cleanup_protokoll_", vorn2[] = "ps5cleanup_log_";   /* 1.4: neuer Name, der bis 1.3 gilt weiter */
    size_t l = strlen(n), lv = !strncmp(n, vorn2, sizeof vorn2 - 1) ? sizeof vorn2 - 1 : sizeof vorn - 1;
    if (l < lv + 5 || (strncmp(n, vorn, sizeof vorn - 1) && strncmp(n, vorn2, sizeof vorn2 - 1)) || strcmp(n + l - 4, ".txt")) return 0;
    for (size_t i = lv; i < l - 4; i++) if (!((n[i] >= '0' && n[i] <= '9') || n[i] == '_' || n[i] == '-')) return 0;
    return 1;
}
static void sw_protokolle_weg(int m2_bleibt)   /* m2_bleibt: NEU 2.1 (da_Chris86 2.1.2027 12:30: bei "Alles bereinigen" bleibt die M.2, außer der Nutzer will es ausdrücklich) */
{
    static const char *const O[4] = { SO_WURZEL "/data/PS5-Cleanup-Logs", SO_WURZEL "/mnt/ext1/PS5-Cleanup-Logs",   /* 1.4: neuer Name */
                                      SO_WURZEL "/data/PS5-Cleanup-Protokolle", SO_WURZEL "/mnt/ext1/PS5-Cleanup-Protokolle" };   /* bis 1.3 */
    for (int i = 0; i < 4; i++) {
        struct stat sd, st, s2;
        if (lstat(O[i], &sd) || !S_ISDIR(sd.st_mode)) continue;
        if (m2_bleibt && (i & 1)) { selbstweg_log("Protokolle %s - bleiben, die M.2 war nicht gewählt", O[i]); continue; }
        DIR *d = opendir(O[i]);
        if (!d) { selbstweg_log("Protokolle %s - nicht lesbar, bleiben", O[i]); continue; }
        int weg = 0, rest = 0;
        for (struct dirent *e; (e = readdir(d)) != NULL; ) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char f[300]; snprintf(f, sizeof f, "%s/%s", O[i], e->d_name);
            /* Codex-Prüfungen 535/536: nur im selben Ordner auf demselben Laufwerk; vor jedem Löschen wird geprüft, dass der Pfad noch genau den
             * geprüften Ordner bezeichnet (Gerät/Knoten). Über den Ordner-Griff (unlinkat) geht es nicht: auf FW 13.x nimmt die PS5 dort nur
             * ganze Pfade (bau/ps5_systemaufrufe.h). Ein Tausch genau zwischen Prüfung und Löschen bleibt theoretisch möglich - dafür müsste
             * jemand auf der eigenen Konsole während der Deinstallation Ordner austauschen. */
            if (!sw_prot_name(e->d_name) || lstat(f, &st) || !S_ISREG(st.st_mode) || st.st_dev != sd.st_dev) { rest++; continue; }
            if (lstat(O[i], &s2) || !S_ISDIR(s2.st_mode) || s2.st_dev != sd.st_dev || s2.st_ino != sd.st_ino) { rest++; break; }
            if (unlink(f)) rest++; else weg++;
        }
        closedir(d);
        int ow = !rest && !rmdir(O[i]);
        selbstweg_log("Protokolle %s - %d entfernt, %d bleiben, Ordner %s", O[i], weg, rest, ow ? "entfernt" : "bleibt");
    }
}

/* NEU 1.4 (PS5-Test da_Chris86 25.11.2026 21:37: nach dem Deinstallieren bot PS5 Cleanup "Web-Zwischenspeicher: PSCL00001" zum Löschen an):
 * den Web-Zwischenspeicher, den die PS5 für unsere App anlegt, mit entfernen - nur genau diesen Ordner, nur auf demselben Laufwerk,
 * Verknüpfungen werden selbst entfernt und nie verfolgt, höchstens 8 Ebenen tief. */
static int sw_baum_weg(const char *p, dev_t dev, int tiefe)
{
    struct stat st;
    if (lstat(p, &st)) return errno == ENOENT ? 0 : -1;
    if (st.st_dev != dev) return -1;
    if (!S_ISDIR(st.st_mode)) return unlink(p) ? -1 : 0;
    if (tiefe > 8) return -1;
    DIR *d = opendir(p);
    if (!d) return -1;
    int rest = 0;
    for (struct dirent *e; (e = readdir(d)) != NULL; ) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char f[600]; int l = snprintf(f, sizeof f, "%s/%s", p, e->d_name);
        if (l < 0 || (size_t)l >= sizeof f) { rest++; continue; }
        if (sw_baum_weg(f, dev, tiefe + 1)) rest++;
    }
    closedir(d);
    return rest || rmdir(p) ? -1 : 0;
}
static void sw_webcache_weg(void)
{
    /* NEU 1.9 (da_Chris86 19.12.2026): auch der Web-Zwischenspeicher der Oberfläche (PSCL00002) - er blieb sonst als Rest */
    static const char *const ws[] = { SO_WURZEL "/system_data/httpcache/nobackup/" SW_KACHEL_ID, SO_WURZEL "/system_data/httpcache/nobackup/PSCL00002" };
    for (int i = 0; i < 2; i++) {
        const char *w = ws[i];
        struct stat st;
        if (lstat(w, &st) || !S_ISDIR(st.st_mode)) continue;
        int r = sw_baum_weg(w, st.st_dev, 0);
        selbstweg_log("Web-Zwischenspeicher %s -> %s", w, r ? "bleibt (nicht alles entfernbar)" : "entfernt");
    }
}

int selbstweg_ausfuehren(int kachel, int startordner, int m2_bleibt, char *erg, size_t el)
{
    selbstweg_log("Beginn - Kachel %s, Startordner %s, Hintergrundteil Prozess %d", kachel ? "ja" : "nein", startordner ? "ja" : "nein", (int)getpid());
    sw_ausgetragen = 0;   /* NEU 1.4: gilt je Lauf */
    char kg[400] = "", sg[400] = "";
    int k = kachel ? (app_ordner_da() ? selbstweg_app(kg, sizeof kg) : selbstweg_kachel(kg, sizeof kg)) : 0;   /* NEU 1.4: App statt Web-Kachel (Codex-Prüfung 529: jeder Ordner dort - fremd wird gemeldet, nicht angefasst) */
    if (kachel) selbstweg_log("Kachel -> %d %s", k, kg);
    int s = 0;
    if (startordner) {
        /* ohne ausgetragene Kachel bleibt der Startordner - sonst bliebe eine Kachel, die nichts mehr starten kann */
        /* -3: eigener Code (Review 30.10.2026). NEU 1.1 (Codex-Prüfung 323): fehlt der Startordner schon, heißt es nicht "bleibt" */
        if (kachel && k < 0) {
            if (so_zustand() == 0) { s = 0; snprintf(sg, sizeof sg, SWT("war nicht da", "was not there")); }
            else { s = -3; snprintf(sg, sizeof sg, SWT("bleibt, weil die Kachel nicht entfernt ist", "stays because the tile was not removed")); }
        }
        else s = selbstweg_startordner(sg, sizeof sg);
        selbstweg_log("Startordner -> %d %s", s, sg);
    }
    /* Codex-Prüfung 205 (2): bleibt die Kachel (Sony lehnt ab), läuft der Startordner-Teil nicht - so_zurueck räumt dann nur eine alte Marke weg
     * (/system_ex bleibt bis zum Neustart beschreibbar, 14.11.2026) */
    if (kachel && k < 0) { int zr = so_zurueck(); selbstweg_log("Kachel bleibt - /system_ex bleibt bis zum Neustart beschreibbar (%d)", zr); }
    /* NEU 1.1 (da_Chris86 15.11.2026 07:48, Punkt 1): die Meldung unterscheidet Kachel und Startordner - was bleibt, steht in der Meldung UND im
     * Protokoll. Bis 1.0.10 (da_Chris86 30.10.2026 00:26) gab es zum Startordner keinen Hinweis, er stand nur im Kernel-Protokoll; so hieß es
     * SWT("PS5 Cleanup wurde entfernt.", "PS5 Cleanup was removed."), auch wenn der Startordner blieb. */
    /* NEU 1.4 (Codex-Prüfung 535): den leeren Arbeitsordner der Kachel nur, wenn WIR die Kachel eben ausgetragen haben und keine Kachel
     * mit dieser Kennung mehr eingetragen ist (sonst könnte er einer anderen App gehören). Bleibt er, gilt die Kachel als "Rest bleibt". */
    /* Codex-Prüfung 536: nur, wenn sw_austragen in diesem Lauf die Kachel wirklich bei Sony ausgetragen hat (sw_ausgetragen) - k allein belegt
     * das nicht. Lässt es sich nicht prüfen, ist das ein Rest (nie "wurde entfernt" ohne Prüfung); ein Rest wird an schon gemeldete angehängt. */
    if (kachel && k >= 1 && sw_ausgetragen && (!startordner || s >= 0)) {
        char lg[300] = "";
        int eg = sw_eingetragen(), app = sw_da(SW_APP), lo = 0;
        if (eg == 0 && !app) lo = sw_kachel_leerordner(lg, sizeof lg);
        else if (sw_da(SO_WURZEL "/system_ex/app/" SW_KACHEL_ID)) {
            selbstweg_log("Leerer Kachel-Arbeitsordner: Kachel %s eingetragen=%d, Kachel-Ordner %s - nicht angefasst", SW_KACHEL_ID, eg, app ? "da" : "weg");
            snprintf(lg, sizeof lg, SWT("%s (nicht prüfbar, ob er zu PS5 Cleanup gehört)", "%s (could not check whether it belongs to PS5 Cleanup)"), SO_WURZEL "/system_ex/app/" SW_KACHEL_ID);
            lo = -1;
        }
        if (lo < 0) {
            size_t kl = k == 2 ? strlen(kg) : 0;
            if (kl) snprintf(kg + kl, sizeof kg - kl, ", %s", lg); else snprintf(kg, sizeof kg, "%s", lg);
            k = 2;
        }
    }
    int kachel_weg = !kachel || k >= 0;      /* aus dem Menü (k: 1 entfernt, 0 war nicht da, 2 entfernt, Kachel-Infos bleiben) */
    int kachel_rest = kachel && k == 2;
    int start_ok = !startordner || s >= 0;   /* s: 1 = entfernt, 0 = war nicht (mehr) da */
    if (kachel_weg && !kachel_rest && start_ok) snprintf(erg, el, SWT("PS5 Cleanup wurde entfernt.", "PS5 Cleanup was removed."));
    else {
        size_t n = strlen(sg);
        if (n && sg[n - 1] == '.') sg[n - 1] = 0;   /* die Gründe enden teils mit Punkt, teils nicht */
        int l = snprintf(erg, el, "PS5 Cleanup:");
        #define SW_DAZU(...) do { if (l >= 0 && (size_t)l < el) l += snprintf(erg + l, el - (size_t)l, __VA_ARGS__); } while (0)
        if (!kachel_weg) SW_DAZU(SWT(" Die Kachel ließ sich nicht entfernen (%s).", " The tile could not be removed (%s)."), kg);
        else if (kachel_rest) SW_DAZU(SWT(" Die Kachel ist nicht mehr im Menü. Von ihr bleibt noch: %s.", " The tile is no longer in the menu. Still left of it: %s."), kg);
        else if (kachel) SW_DAZU(SWT(" Die Kachel ist entfernt.", " The tile is removed."));
        if (!start_ok) {
            if (s == -3) SW_DAZU(SWT(" Der Startordner %s bleibt deshalb auch.", " The start folder %s therefore stays too."), SO_DIR);
            else if (strstr(sg, SO_DIR)) SW_DAZU(SWT(" Der Startordner ist noch da: %s.", " The start folder is still there: %s."), sg);
            else SW_DAZU(SWT(" Der Startordner %s ist noch da: %s.", " The start folder %s is still there: %s."), SO_DIR, sg[0] ? sg : SWT("ohne Angabe", "no reason given"));
        }
        #undef SW_DAZU
    }
    selbstweg_log("Zusammenfassung: Kachel %d (%s), Startordner %d (%s), Schreibschutz jetzt=%d", k, kg, s, sg, so_ist_ro());
    selbstweg_log("ERGEBNIS: Kachel %s, Startordner %s - %s",
                  !kachel ? "nicht beauftragt" : k == 2 ? "aus dem Menü, Kachel-Infos bleiben" : k >= 0 ? "entfernt (geprüft)" : "bleibt",
                  !startordner ? "nicht beauftragt" : s == 1 ? "entfernt (geprüft)" : s == 0 ? SWT("war nicht da", "was not there") : "bleibt", erg);
    /* NEU 1.4 (PS5-Test 25.11.2026 23:02): Web-Zwischenspeicher und Arbeitsordner der App gehen mit, sobald die Kachel aus dem Menü ist - auch
     * wenn ein leerer Ordner bleibt; die Protokolle nur bei vollständiger Entfernung (da_Chris86 25.11.2026: sonst zum Nachsehen) */
    if (kachel && kachel_weg && start_ok) {
        static const char ta[] = SO_WURZEL "/user/temp/share/" SW_KACHEL_ID;
        struct stat st;
        if (!lstat(ta, &st) && S_ISDIR(st.st_mode)) selbstweg_log("%s (leerer Arbeitsordner der App) -> %s", ta, rmdir(ta) ? "bleibt (nicht leer oder gesperrt)" : "entfernt");
        /* NEU 2.0 (Test .24 25.12.2026 "Alles bereinigen"): den Aufnahme-Zwischenordner legt die PS5 beim Beenden der App neu an -
         * nach dem Loeschen durch die App; erst hier (App beendet) bleibt er weg. rmdir: nur, wenn er leer ist */
        static const char ct[] = SO_WURZEL "/user/av_contents/content_tmp/" SW_KACHEL_ID;
        if (!lstat(ct, &st) && S_ISDIR(st.st_mode)) selbstweg_log("%s (leerer Aufnahme-Zwischenordner der App) -> %s", ct, rmdir(ct) ? "bleibt (nicht leer oder gesperrt)" : "entfernt");
        sw_webcache_weg();
    }
    if (kachel_weg && !kachel_rest && start_ok) sw_protokolle_weg(m2_bleibt);   /* NEU 1.4: ganz entfernt - Protokolle auf der Konsole gehen mit */
    return kachel_weg && !kachel_rest && start_ok;
}
#else
/* Simulation: nie etwas löschen - der Hintergrundteil nimmt keinen Auftrag an (ps5cleanup.c) */
int selbstweg_kachel(char *g, size_t gl) { snprintf(g, gl, "Simulation"); return -1; }
int selbstweg_kachel_da(void) { return -1; }
int selbstweg_startordner(char *g, size_t gl) { snprintf(g, gl, "Simulation"); return -1; }
int selbstweg_ausfuehren(int kachel, int startordner, int m2_bleibt, char *erg, size_t el) { (void)kachel; (void)startordner; (void)m2_bleibt; snprintf(erg, el, "SIMULATION: nichts entfernt."); selbstweg_log("ERGEBNIS: Simulation - nichts entfernt"); return 0; }
#endif
