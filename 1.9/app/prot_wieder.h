/* NEU 1.9 (Ruhemodus-Test auf der Testkonsole .102, 13.12.2026 15:47): im Ruhemodus hängt die PS5 den USB-Stick aus und beim Aufwachen
 * neu ein (Kernel-Protokoll: "device(/dev/da1p2) is mounted to /mnt/usb0 with exfat" vor "ShellUI : resume start"). Die offene
 * Protokoll-Datei zeigte danach ins Leere - jede weitere Zeile scheiterte, die Oberfläche meldete ehrlich "nicht vollständig gespeichert",
 * das Protokoll endete beim Einschlafen. Jetzt: scheitert das Schreiben, wird DIESELBE Datei einmal neu geöffnet und weitergeschrieben,
 * mit einem Vermerk samt Grund in der Datei (kein stummer Abbruch).
 * Neu geöffnet wird nur eine schon vorhandene normale Datei unter dem gemerkten Pfad: nie neu angelegt, nie einem Verweis gefolgt.
 * Der FILE-Zeiger bleibt derselbe (die neue Verbindung kommt per dup2 unter seine Dateinummer) - alle, die ihn halten, schreiben danach
 * einfach weiter; an den Sperren (G.m, prot_io_m) ändert sich nichts.
 * Eigene Datei, damit test/kern/test_prot_wieder.c genau diesen Code auf dem PC prüft. */
#ifndef PROT_WIEDER_H
#define PROT_WIEDER_H
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
/* bewusst ohne <unistd.h>: app.c hat eine eigene Funktion dup() und bindet unistd.h nicht ganz ein (Gesamttest 674, PS5-Bau:
 * "conflicting types for 'dup'") - nur die zwei nötigen Funktionen, gleiche Form wie in unistd.h */
int close(int);
int dup2(int, int);

/* 0 = f schreibt jetzt wieder in die Datei unter pfad, sonst der Grund (errno-Wert) - dann bleibt f, wie es war */
static int prot_wieder_oeffnen(FILE *f, const char *pfad)
{
    if (!f || !pfad || !pfad[0]) return EINVAL;
    int alt = fileno(f);
    if (alt < 0) return EBADF;
    errno = 0;
    /* ohne O_CREAT: fehlt die Datei, wird sie nicht neu angelegt. O_NONBLOCK: läge unter dem Namen eine Pipe, hinge open sonst für immer
     * (der Schreibfaden hält dabei prot_io_m) - für normale Dateien danach wieder aus */
    int fd = open(pfad, O_WRONLY | O_APPEND | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return errno ? errno : EIO;
    struct stat st;
    if (fstat(fd, &st) != 0) { int e = errno ? errno : EIO; close(fd); return e; }
    if (!S_ISREG(st.st_mode)) { close(fd); return EINVAL; }
    int fl = fcntl(fd, F_GETFL);
    if (fl < 0 || fcntl(fd, F_SETFL, fl & ~O_NONBLOCK) < 0) { int e = errno ? errno : EIO; close(fd); return e; }
    if (dup2(fd, alt) < 0) { int e = errno ? errno : EIO; close(fd); return e; }
    close(fd);
    (void)fcntl(alt, F_SETFD, FD_CLOEXEC);   /* dup2 nimmt das Merkmal nicht mit - wie beim ersten Öffnen */
    clearerr(f);
    return 0;
}

/* einen Stapel fertiger Zeilen (b, n) schreiben, davor ggf. den Hinweis auf verlorene Zeilen (verl > 0: v1 <verl> v2).
 * true = der Stapel steht in der Datei. */
static bool prot_stapel_einmal(FILE *f, const char *b, size_t n, long long verl, const char *v1, const char *v2)
{
    bool ok = true;
    if (verl > 0) ok = fprintf(f, "%s%lld%s\r\n", v1, verl, v2) >= 0;
    return ok && (n == 0 || fwrite(b, 1, n, f) == n) && fflush(f) == 0 && !ferror(f);
}

/* wie prot_stapel_einmal; scheitert es, die Datei einmal neu öffnen, den Vermerk (vermerk + Grund + ")") und den Stapel noch einmal
 * schreiben. Was beim gescheiterten Versuch schon ankam, kann danach doppelt stehen, und scheiterte schon eine frühere Runde ganz,
 * fehlen davor Zeilen - beides sagt der Vermerk (Prüfung 674 P3-1). *wieder (falls gesetzt) = true,
 * wenn neu geöffnet wurde. false = auch danach nicht geschrieben (die Zeilen fehlen in dieser Datei). */
static bool prot_stapel(FILE *f, const char *pfad, const char *b, size_t n, long long verl, const char *v1, const char *v2,
                        const char *vermerk, bool *wieder)
{
    if (wieder) *wieder = false;
    errno = 0;
    if (prot_stapel_einmal(f, b, n, verl, v1, v2)) return true;
    int grund = errno ? errno : EIO;
    if (prot_wieder_oeffnen(f, pfad) != 0) return false;
    if (wieder) *wieder = true;
    bool ok = fprintf(f, "\r\n%s%s)\r\n", vermerk, strerror(grund)) >= 0;   /* Prüfung 674 P3-3: eigene Zeile, auch nach einer halben */
    return ok && prot_stapel_einmal(f, b, n, verl, v1, v2);
}
#endif
