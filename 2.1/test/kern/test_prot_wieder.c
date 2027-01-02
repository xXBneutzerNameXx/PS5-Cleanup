/* NEU 1.9 (Ruhemodus-Test .102, 13.12.2026): prüft app/prot_wieder.h - die Protokoll-Datei wird nach einem Schreibfehler einmal neu
 * geöffnet (der USB-Stick war im Ruhemodus ausgehängt). Nachgestellt wird die "tote" Verbindung, indem unter die Dateinummer des FILE
 * eine nur lesbare Verbindung gelegt wird - Schreiben scheitert dann wie nach dem Aushängen (EBADF), der Pfad ist aber wieder da.
 * Nicht nachstellbar am PC: das echte Aus-/Einhängen des Sticks auf der PS5 (das bestätigt nur der Test auf der Konsole). Läuft in WSL. */
#include "../../app/prot_wieder.h"
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

static int fehler;
static void pruefe(int ok, const char *was) { printf("%s %s\n", ok ? "OK  " : "FAIL", was); if (!ok) fehler++; }
static const char *V1 = "(missing here: ", *V2 = " lines)", *VM = "(VERMERK neu geöffnet, Grund: ";

static char *lesen(const char *p)
{
    static char b[65536]; FILE *f = fopen(p, "rb"); if (!f) return NULL;
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; return b;
}
static int zaehle(const char *h, const char *n) { int c = 0; for (const char *p = h; (p = strstr(p, n)); p += strlen(n)) c++; return c; }
static FILE *neu(const char *p)
{
    unlink(p);
    int fd = open(p, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
    return fd >= 0 ? fdopen(fd, "a") : NULL;
}
static void toten(FILE *f) { int r = open("/dev/null", O_RDONLY); dup2(r, fileno(f)); close(r); }   /* Verbindung "weg" */

int main(int argc, char **argv)
{
    const char *o = argc > 1 ? argv[1] : ".";
    char p[512], q[512]; snprintf(p, sizeof p, "%s/prot_test.txt", o); snprintf(q, sizeof q, "%s/prot_ziel.txt", o);
    bool w;

    puts("== 1. Normalfall: Stapel geht ohne Neu-Öffnen in die Datei");
    FILE *f = neu(p);
    pruefe(f != NULL, "Datei angelegt");
    pruefe(prot_stapel(f, p, "10:00:00 eins\r\n", 15, 0, V1, V2, VM, &w) && !w, "Stapel geschrieben, nicht neu geöffnet");
    pruefe(prot_stapel(f, p, "10:00:01 zwei\r\n", 15, 3, V1, V2, VM, &w) && !w, "Stapel mit Hinweis auf 3 verlorene Zeilen");
    char *t = lesen(p);
    pruefe(t && strstr(t, "eins") && strstr(t, "(missing here: 3 lines)") && strstr(t, "zwei") && !strstr(t, "VERMERK"), "Inhalt stimmt, kein Vermerk");

    puts("== 2. Verbindung weg (wie nach dem Ruhemodus), Datei noch da: neu öffnen und weiterschreiben");
    toten(f);
    FILE *vorher = f;
    pruefe(prot_stapel(f, p, "10:00:02 drei\r\n", 15, 0, V1, V2, VM, &w), "Stapel nach dem Neu-Öffnen geschrieben");
    pruefe(w, "als neu geöffnet gemeldet");
    pruefe(f == vorher, "derselbe FILE-Zeiger");
    pruefe((fcntl(fileno(f), F_GETFD) & FD_CLOEXEC) != 0, "close-on-exec wie beim ersten Öffnen");
    pruefe(prot_stapel(f, p, "10:00:03 vier\r\n", 15, 0, V1, V2, VM, &w) && !w, "danach wieder normal (ohne Neu-Öffnen)");
    t = lesen(p);
    pruefe(t && zaehle(t, "eins") == 1 && zaehle(t, "zwei") == 1, "frühere Zeilen unverändert (je einmal)");
    pruefe(t && zaehle(t, "VERMERK") == 1 && strstr(t, "Bad file descriptor)"), "genau ein Vermerk mit Grund");
    pruefe(t && strstr(t, "VERMERK") && strstr(strstr(t, "VERMERK"), "drei") && strstr(t, "vier"), "Zeile drei nach dem Vermerk, Zeile vier dahinter");
    printf("INFO Datei nach Fall 2:\n%s", t ? t : "(nicht lesbar)\n");
    fclose(f);

    puts("== 3. Verbindung weg und Datei gelöscht (anderer Stick): nicht neu anlegen");
    f = neu(p); prot_stapel(f, p, "x\r\n", 3, 0, V1, V2, VM, &w); toten(f); unlink(p);
    pruefe(!prot_stapel(f, p, "y\r\n", 3, 0, V1, V2, VM, &w) && !w, "Stapel nicht geschrieben");
    pruefe(access(p, F_OK) != 0, "keine neue Datei angelegt");
    pruefe(prot_wieder_oeffnen(f, p) == ENOENT, "Grund: Datei fehlt (ENOENT)");
    fclose(f);

    puts("== 4. Unter dem Pfad liegt ein Verweis: nicht folgen");
    f = neu(p); toten(f); unlink(p);
    FILE *z = fopen(q, "w"); fputs("ziel\n", z); fclose(z);
    pruefe(symlink(q, p) == 0, "Verweis angelegt");
    pruefe(!prot_stapel(f, p, "y\r\n", 3, 0, V1, V2, VM, &w), "Stapel nicht geschrieben");
    t = lesen(q); pruefe(t && strcmp(t, "ziel\n") == 0, "Ziel des Verweises unverändert");
    fclose(f); unlink(p); unlink(q);

    puts("== 5. Unter dem Pfad liegt ein Ordner: nicht anfassen");
    f = neu(p); toten(f); unlink(p);
    pruefe(mkdir(p, 0755) == 0, "Ordner angelegt");
    pruefe(prot_wieder_oeffnen(f, p) != 0, "nicht neu geöffnet");
    fclose(f); rmdir(p);

    puts("== 6. Erste Runde scheitert ganz (Stick noch weg), zweite klappt (Prüfung 674 P3-1)");
    f = neu(p); prot_stapel(f, p, "a1\r\n", 4, 0, V1, V2, VM, &w); toten(f);
    pruefe(rename(p, q) == 0, "Datei vorübergehend weg");
    pruefe(!prot_stapel(f, p, "a2\r\n", 4, 0, V1, V2, VM, &w) && !w, "erste Runde: nicht geschrieben");
    pruefe(rename(q, p) == 0, "Datei wieder da");
    pruefe(prot_stapel(f, p, "a3\r\n", 4, 0, V1, V2, VM, &w) && w, "zweite Runde: neu geöffnet und geschrieben");
    t = lesen(p);
    pruefe(t && strstr(t, "a1") && !strstr(t, "a2") && strstr(t, "VERMERK") && strstr(t, "a3"), "a1, Vermerk, a3 (a2 fehlt - der Vermerk sagt es)");
    pruefe(t && strstr(t, "\r\n(VERMERK"), "Vermerk beginnt in einer eigenen Zeile (P3-3)");
    fclose(f); unlink(p);

    puts("== 7. Unter dem Pfad liegt eine Pipe: nicht hängen bleiben");
    f = neu(p); toten(f); unlink(p);
    pruefe(mkfifo(p, 0644) == 0, "Pipe angelegt");
    pruefe(prot_wieder_oeffnen(f, p) != 0, "nicht neu geöffnet, sofort zurück");
    fclose(f); unlink(p);

    puts("== 8. Ungültige Angaben");
    pruefe(prot_wieder_oeffnen(NULL, p) == EINVAL, "ohne Datei: EINVAL");
    f = neu(p);
    pruefe(prot_wieder_oeffnen(f, "") == EINVAL, "ohne Pfad: EINVAL");
    fclose(f); unlink(p);

    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
