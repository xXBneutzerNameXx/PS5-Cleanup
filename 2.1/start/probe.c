/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 1.4 - Kachel-Probe, siehe probe.h. Nur in der Testfassung "probe" gebaut. */
#include "probe.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/event.h>
#include <sys/stat.h>
#include <ps5/klog.h>
#include "start_hbldr.h"

int sceKernelGetAppInfo(pid_t pid, void *info);

static pthread_mutex_t pm = PTHREAD_MUTEX_INITIALIZER;
static int zeilen;

void probe_zeile(const char *fmt, ...)
{
    char z[600]; va_list ap; va_start(ap, fmt); vsnprintf(z, sizeof z, fmt, ap); va_end(ap);
    klog_printf("PS5 Cleanup PROBE: %s\n", z);
    pthread_mutex_lock(&pm);
    if (zeilen < 400) {
        zeilen++;
        char p[80]; struct stat st;
        for (int i = 0; i < 8; i++) {
            snprintf(p, sizeof p, "/mnt/usb%d/PS5-Cleanup-Test", i);
            if (lstat(p, &st) || !S_ISDIR(st.st_mode)) continue;
            snprintf(p, sizeof p, "/mnt/usb%d/PS5-Cleanup-Test/kachel_probe.txt", i);
            int fd = open(p, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW, 0644);
            if (fd < 0) break;
            time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
            char zz[680]; int n = snprintf(zz, sizeof zz, "%02d:%02d:%02d %s\r\n", tm.tm_hour, tm.tm_min, tm.tm_sec, z);
            if (n > 0) (void)write(fd, zz, (size_t)(n < (int)sizeof zz ? n : (int)sizeof zz - 1));
            close(fd);
            break;
        }
    }
    pthread_mutex_unlock(&pm);
}

void probe_kennung(pid_t pid, char *t, unsigned n)
{
    unsigned char info[0x80]; memset(info, 0, sizeof info);
    int r = sceKernelGetAppInfo(pid, info);
    if (r) { snprintf(t, n, "keine App-Angaben (0x%08X)", (unsigned)r); return; }
    /* Aufbau je nach Firmware leicht anders (SDK-Beispiele ps/test_privileges) - darum die Kennung im Puffer suchen */
    char kenn[16] = "";
    for (unsigned i = 0; i + 9 <= sizeof info; i++) {
        int ok = 1;
        for (int j = 0; j < 4; j++) if (info[i + j] < 'A' || info[i + j] > 'Z') ok = 0;
        for (int j = 4; j < 9; j++) if (info[i + j] < '0' || info[i + j] > '9') ok = 0;
        if (ok) { memcpy(kenn, info + i, 9); kenn[9] = 0; break; }
    }
    uint32_t app; memcpy(&app, info, 4);
    snprintf(t, n, "Kennung %s, App 0x%x", kenn[0] ? kenn : "(keine)", app);
}

static void *waechter(void *x)
{
    (void)x;
    pid_t sc = start_hbldr_find_pid("SceSysCore.elf");
    if (sc <= 0) { probe_zeile("Wächter: SceSysCore nicht gefunden (%d) - keine Startbeobachtung", (int)sc); return NULL; }
    int kq = kqueue();
    if (kq < 0) { probe_zeile("Wächter: kqueue %s", strerror(errno)); return NULL; }
    struct kevent ev;
    EV_SET(&ev, sc, EVFILT_PROC, EV_ADD | EV_ENABLE | EV_CLEAR, NOTE_FORK | NOTE_EXEC | NOTE_TRACK, 0, 0);
    if (kevent(kq, &ev, 1, 0, 0, 0) < 0) { probe_zeile("Wächter: kevent %s", strerror(errno)); close(kq); return NULL; }
    probe_zeile("Wächter läuft (nur lesend): beobachtet Prozessstarts unter SceSysCore (Prozess %d)", (int)sc);
    int n = 0;
    while (n < 150) {
        struct kevent e;
        int r = kevent(kq, 0, 0, &e, 1, NULL);
        if (r < 0) { if (errno == EINTR) continue; probe_zeile("Wächter: kevent-Fehler %s - Ende", strerror(errno)); break; }
        if (r == 0) continue;
        char t[160];
        if (e.fflags & NOTE_CHILD) { probe_kennung((pid_t)e.ident, t, sizeof t); probe_zeile("Start: Prozess %d (von %ld) beim Abzweigen: %s", (int)e.ident, (long)e.data, t); n++; }
        else if (e.fflags & NOTE_EXEC) { probe_kennung((pid_t)e.ident, t, sizeof t); probe_zeile("Start: Prozess %d nach dem Laden: %s", (int)e.ident, t); n++; }
        else if (e.fflags & NOTE_TRACKERR) { probe_zeile("Wächter: Prozess konnte nicht mitverfolgt werden"); n++; }
    }
    probe_zeile("Wächter: genug gesehen (%d Ereignisse) - Ende der Beobachtung", n);
    close(kq);
    return NULL;
}

int probe_waechter_starten(void)
{
    pthread_t th;
    if (pthread_create(&th, NULL, waechter, NULL)) return -1;
    pthread_detach(th);
    return 0;
}
