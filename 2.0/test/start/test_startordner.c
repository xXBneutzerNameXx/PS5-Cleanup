/* PS5 Cleanup 2.0 - NEU 29.12.2026: Startordner mit der gepackten App (start/startordner.h so_einrichten, SO_MIT_APP). Sony und Einhängen sind nachgebildet.
 *   test_startordner neu | beschaedigt */
#include "../../start/startordner.h"
#include <sys/resource.h>
int TEST_RO = 0, TEST_NMOUNT = 0; static int F = 0;
int nmount(struct iovec *iov, unsigned n, int flags) { (void)iov; (void)n; TEST_NMOUNT++; if (!(flags & MNT_RDONLY)) TEST_RO = 0; return 0; }
int test_statfs(const char *p, struct statfs *s) { (void)p; memset(s, 0, sizeof *s); s->f_flags = TEST_RO ? MNT_RDONLY : 0; return 0; }
static void pr(int ok, const char *was) { printf("%s %s\n", ok ? "OK  " : "FAIL", was); if (!ok) F++; }
static int wie(const char *p, const char *q)
{
    size_t a = 0, b = 0; unsigned char *x = so_lesen(p, &a), *y = so_lesen(q, &b); int ok = x && y && a == b && !memcmp(x, y, a); free(x); free(y); return ok;
}
static long long zeit(const char *p) { struct stat s; return lstat(p, &s) ? -1 : (long long)s.st_mtim.tv_sec * 1000000000 + s.st_mtim.tv_nsec; }
int main(int c, char **v)
{
    if (c != 2) return 2;
    char t[400] = "x"; int u = 7;
    if (!strcmp(v[1], "beschaedigt")) {
        TEST_RO = 1; int r = so_einrichten(t, sizeof t, &u); printf("     %d %s\n", r, t);
        pr(r == -1 && strstr(t, "beschädigt") && u == 0 && TEST_NMOUNT == 0 && access(SO_DIR, F_OK), "beschädigt: gesagt, /system_ex nicht umgehängt, kein Ordner angelegt");
        return F != 0;
    }
    TEST_RO = 1; int r = so_einrichten(t, sizeof t, &u); printf("     %d %s\n", r, t);
    pr(r == 0 && u == 1 && so_zustand() == 1 && wie(SO_EBOOT, EBOOT_ROH) && wie(SO_LIBC, LIBC_ROH), "neu: Startordner angelegt, eboot.bin und libc.prx Byte für Byte die aus dem Bau");
    long long z1 = zeit(SO_EBOOT); usleep(20000); u = 7; r = so_einrichten(t, sizeof t, &u);
    pr(r == 0 && u == 0 && zeit(SO_EBOOT) == z1 && TEST_NMOUNT == 1, "zweiter Start: schon bereit, nichts geschrieben");
    int fd = open(SO_EBOOT, O_WRONLY); if (pwrite(fd, "?", 1, 1000000) != 1) F++; close(fd);
    r = so_einrichten(t, sizeof t, &u); pr(r == 0 && wie(SO_EBOOT, EBOOT_ROH), "ein Byte in eboot.bin anders: wird erneuert");
    fd = open(SO_LIBC, O_WRONLY | O_TRUNC); close(fd); r = so_einrichten(t, sizeof t, &u); pr(r == 0 && wie(SO_LIBC, LIBC_ROH), "libc.prx leer: wird erneuert");
    unlink(SO_PARAMP); r = so_einrichten(t, sizeof t, &u); pr(r == 0 && so_datei(SO_PARAMP, (off_t)(sizeof SO_PARAM - 1)), "param.json fehlt: kommt wieder");
    rename(SO_EBOOT, SO_WURZEL "/echt.bin"); if (symlink(SO_WURZEL "/echt.bin", SO_EBOOT)) F++; r = so_einrichten(t, sizeof t, &u);
    pr(r == -1 && strstr(t, "nichts überschrieben") && wie(SO_WURZEL "/echt.bin", EBOOT_ROH), "eboot.bin ist eine Verknüpfung: nichts angefasst"); unlink(SO_EBOOT); rename(SO_WURZEL "/echt.bin", SO_EBOOT);
    unlink(SO_MARKE); z1 = zeit(SO_EBOOT); r = so_einrichten(t, sizeof t, &u); pr(r == -1 && zeit(SO_EBOOT) == z1, "Ordner ohne unsere Markierung: nichts angefasst");
    return F != 0;
}
