/* PS5 Cleanup 1.6 - PC-Test: Update der App durch eine neuere ELF (start/app_kachel.c: app_version_vgl, app_ist_aktuell,
 * app_dateien_schreiben). NEU 07.12.2026 (da_Chris86: "können wir solche Update-Prozederes nicht irgendwie simulieren?").
 * Die App liegt in einem Testordner (SO_WURZEL); eingebettet ist die echte 1.6-App aus dem Bau (app/ausgabe/kachel_echt).
 *   test_app_update <fall> <ordner_mit_1.5_app>
 * Nicht nachgebildet (nur auf der PS5): Rechte und Einbindung der Kachel durch Sony, laufende App / laufender Hintergrund. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include "../../start/app_kachel.h"

int SW_EN = 0;
int TEST_RO = 0, TEST_NMOUNT = 0;
int nmount(struct iovec *iov, unsigned n, int flags) { (void)iov; (void)n; (void)flags; return 0; }
int test_statfs(const char *p, struct statfs *s) { (void)p; memset(s, 0, sizeof *s); return 0; }

extern const unsigned char app_param[], app_param_ende[], app_icon[], app_icon_ende[];

static int F = 0;
static void pr(const char *was, int ok) { printf("%s %s\n", ok ? "OK  " : "FAIL", was); if (!ok) F++; }
static long groesse(const char *p) { struct stat s; return stat(p, &s) ? -1 : (long)s.st_size; }
static int gleich(const char *p, const unsigned char *a, const unsigned char *e)
{
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    size_t n = (size_t)(e - a); unsigned char *b = malloc(n + 1); size_t r = fread(b, 1, n + 1, f); fclose(f);
    int ok = r == n && !memcmp(a, b, n); free(b); return ok;
}
/* NEU 2.0: eingebettet ist gepackt - verglichen wird mit der Datei aus dem Bau der App */
static int wie_datei(const char *p, const char *quelle)
{
    FILE *f = fopen(quelle, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); rewind(f); unsigned char *b = malloc(n); size_t r = fread(b, 1, n, f); fclose(f);
    int ok = r == n && n > 0 && gleich(p, b, b + n); free(b); return ok;
}
static int lies(const char *p, char *b, size_t n) { FILE *f = fopen(p, "rb"); if (!f) return 0; size_t r = fread(b, 1, n - 1, f); fclose(f); b[r] = 0; return 1; }
static void schreib(const char *p, const char *t) { FILE *f = fopen(p, "wb"); if (f) { fputs(t, f); fclose(f); } }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    const char *fall = argv[1];
    char t[600] = "", v[32] = "", m[200] = "";
    const char *ORD = APP_ORDNER;
    if (!strcmp(fall, "von15") || !strcmp(fall, "von15_elf") || !strcmp(fall, "von14")) {
        /* von15: App aus der veröffentlichten 1.5-App-ZIP (FTP-Kopie, Markierung wie in der ZIP); von15_elf: wie von der 1.5-ELF
         * installiert ("PS5CLEANUP-APP <Kennung> v1.5"); von14: Markierung ohne Version */
        if (!strcmp(fall, "von15_elf")) schreib(APP_ORDNER "/.ps5cleanup_app", "PS5CLEANUP-APP 0123456789abcdef v1.5\n");
        if (!strcmp(fall, "von14")) schreib(APP_ORDNER "/.ps5cleanup_app", "PS5CLEANUP-APP 0123456789abcdef\n");
        long alt = groesse(APP_ORDNER "/eboot.bin"), pic = groesse(APP_ORDNER "/sce_sys/pic0.dds"), elf = groesse(APP_ORDNER "/ps5cleanup.elf");
        pr("1.5-App erkannt", app_ist_da() == 1);
        pr("1.5-App gilt nicht als aktuell", app_ist_aktuell() == 0);
        int vg = app_version_vgl(v, sizeof v);
        printf("     Version laut Markierung: '%s', Vergleich %d\n", v, vg);
        pr("diese ELF (" APP_VERSION ") ist neuer als die App", vg == 1);   /* 1.7: Version aus dem Bau statt fest 1.6 */
        /* NEU 1.7 (Punkt 5): Sonys Kopie (/user/appmeta/PSCL00001) mit der alten param.json - wird mit erneuert; pic0.dds darin bleibt */
        mkdir(SO_WURZEL "/user", 0777); mkdir(SO_WURZEL "/user/appmeta", 0777); mkdir(SO_WURZEL "/user/appmeta/PSCL00001", 0777);
        schreib(SO_WURZEL "/user/appmeta/PSCL00001/param.json", "{\"contentVersion\": \"01.005.000\"}");
        schreib(SO_WURZEL "/user/appmeta/PSCL00001/pic0.dds", "alt");
        int r = app_dateien_schreiben(t, sizeof t);
        printf("     app_dateien_schreiben -> %d %s\n", r, t);
        pr("App-Dateien geschrieben", r == 1 && app_teile_heil() == 1);
        pr("Sonys Anzeige: param.json und icon0.png in /user/appmeta/PSCL00001 sind die neuen", gleich(SO_WURZEL "/user/appmeta/PSCL00001/param.json", app_param, app_param_ende)
           && gleich(SO_WURZEL "/user/appmeta/PSCL00001/icon0.png", app_icon, app_icon_ende));
        pr("Sonys Anzeige: sonst nichts angefasst (pic0.dds bleibt)", groesse(SO_WURZEL "/user/appmeta/PSCL00001/pic0.dds") == 3);
        pr("eboot.bin ist jetzt die neue", wie_datei(APP_ORDNER "/eboot.bin", EBOOT_ROH) && groesse(APP_ORDNER "/eboot.bin") != alt);
        pr("libc.prx, param.json, icon0.png sind die neuen", wie_datei(APP_ORDNER "/sce_module/libc.prx", LIBC_ROH)
           && gleich(APP_ORDNER "/sce_sys/param.json", app_param, app_param_ende) && gleich(APP_ORDNER "/sce_sys/icon0.png", app_icon, app_icon_ende));
        lies(APP_ORDNER "/.ps5cleanup_app", m, sizeof m);
        printf("     Markierung danach: %s", m);
        pr("Markierung trägt v" APP_VERSION, strstr(m, " v" APP_VERSION "\n") != NULL);
        pr("keine halbe Installation übrig (.ps5cleanup_app_neu weg)", access(APP_ORDNER "/.ps5cleanup_app_neu", F_OK) != 0);
        pr("App gilt jetzt als aktuell", app_ist_aktuell() == 1);
        pr("App-Version jetzt gleich (kein zweites Update beim nächsten Start)", app_version_vgl(v, sizeof v) == 0);
        pr("Hintergrundbilder pic0.dds bleiben", groesse(APP_ORDNER "/sce_sys/pic0.dds") == pic);
        pr("die ELF in der App fasst dieser Schritt nicht an (das macht der Hintergrund)", groesse(APP_ORDNER "/ps5cleanup.elf") == elf);
        struct stat s; pr("eboot.bin startbar (Rechte 0777)", !stat(APP_ORDNER "/eboot.bin", &s) && (s.st_mode & 0777) == 0777);
    }
    else if (!strcmp(fall, "neuer")) {   /* die App ist neuer (9.9) - diese ELF ändert nichts */
        schreib(APP_ORDNER "/.ps5cleanup_app", "PS5CLEANUP-APP 0123456789abcdef v9.9\n");
        long alt = groesse(APP_ORDNER "/eboot.bin");
        pr("App 9.9 ist neuer (Vergleich -1)", app_version_vgl(v, sizeof v) == -1 && !strcmp(v, "9.9"));
        pr("eboot.bin unverändert", groesse(APP_ORDNER "/eboot.bin") == alt);
    }
    else if (!strcmp(fall, "gleich_anders")) {   /* gleiche Version 1.6, aber andere Dateien (anderer Bau) - wird erneuert */
        char mk[200]; snprintf(mk, sizeof mk, "PS5CLEANUP-APP 0123456789abcdef v%s\n", APP_VERSION); schreib(APP_ORDNER "/.ps5cleanup_app", mk);
        pr("gleiche Version (Vergleich 0)", app_version_vgl(v, sizeof v) == 0);
        pr("anderer Bau gilt nicht als aktuell", app_ist_aktuell() == 0);
        pr("wird erneuert", app_dateien_schreiben(t, sizeof t) == 1 && app_ist_aktuell() == 1);
    }
    else if (!strcmp(fall, "fremd")) {   /* Ordner PSCL00001 ohne unsere Markierung - nie anfassen */
        unlink(APP_ORDNER "/.ps5cleanup_app");
        long alt = groesse(APP_ORDNER "/eboot.bin");
        pr("fremder Ordner ist keine App von PS5 Cleanup", app_ist_da() == 0 && app_version_vgl(v, sizeof v) == -2);
        int r = app_dateien_schreiben(t, sizeof t);
        printf("     app_dateien_schreiben -> %d %s\n", r, t);
        pr("fremder Ordner wird nicht überschrieben", r == -1 && groesse(APP_ORDNER "/eboot.bin") == alt);
    }
    else if (!strcmp(fall, "halb")) {   /* abgebrochene Installation (.ps5cleanup_app_neu liegt noch) - gilt nicht als aktuell, wird fertig */
        pr("erst schreiben", app_dateien_schreiben(t, sizeof t) == 1);
        schreib(APP_ORDNER "/.ps5cleanup_app_neu", "PS5CLEANUP-APP-NEU\n");
        pr("halbe Installation gilt nicht als aktuell", app_ist_aktuell() == 0);
        pr("nächster Start macht sie fertig", app_dateien_schreiben(t, sizeof t) == 1 && app_ist_aktuell() == 1);
    }
    else if (!strcmp(fall, "beschaedigt") || !strcmp(fall, "libc_kaputt") || !strcmp(fall, "eng")) {   /* NEU 2.0: die gepackte App in dieser ELF ist beschädigt
         * oder der Speicher reicht nicht (eng) - die vorhandene App bleibt genau, wie sie ist */
        const int eng = !strcmp(fall, "eng"); pr("Prüfung vor dem Start: heil/beschädigt richtig erkannt", app_teile_heil() == eng);
        if (eng) { long s = 0; FILE *f = fopen("/proc/self/statm", "r"); if (!f || fscanf(f, "%ld", &s) != 1) F++; if (f) fclose(f);
                   struct rlimit l = { (rlim_t)s * 4096 + (20u << 20), (rlim_t)s * 4096 + (20u << 20) }; setrlimit(RLIMIT_AS, &l); }
        long alt = groesse(APP_ORDNER "/eboot.bin"), libc = groesse(APP_ORDNER "/sce_module/libc.prx"); char vor[200] = ""; lies(APP_ORDNER "/.ps5cleanup_app", vor, sizeof vor);
        int r = app_dateien_schreiben(t, sizeof t);
        printf("     app_dateien_schreiben -> %d %s\n", r, t); lies(APP_ORDNER "/.ps5cleanup_app", m, sizeof m);
        pr("Grund genannt", r == -1 && strstr(t, eng ? "zu wenig Speicher" : "beschädigt") != NULL);
        pr("die vorhandene App ist unverändert", alt > 0 && groesse(APP_ORDNER "/eboot.bin") == alt && groesse(APP_ORDNER "/sce_module/libc.prx") == libc && !strcmp(m, vor)
           && access(APP_ORDNER "/.ps5cleanup_app_neu", F_OK) != 0 && access(APP_ORDNER "/eboot.bin.neu", F_OK) != 0);
    }
    else if (!strcmp(fall, "keine")) {   /* gar keine App - nichts zu aktualisieren (Installieren nur über die Optionen) */
        pr("keine App: Vergleich -2", app_version_vgl(v, sizeof v) == -2 && app_ist_da() == 0);
    }
    (void)ORD;
    printf("FEHLER %d\n", F);
    return F ? 1 : 0;
}
