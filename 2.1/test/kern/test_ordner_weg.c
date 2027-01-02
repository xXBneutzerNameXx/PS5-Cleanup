/* PS5 Cleanup 2.1 - NEU 02.01.2027 (F-147): ein Ordner verschwindet zwischen zwei Blicken (Sonys Löschdienst räumt ihn nach seiner Antwort weg).
 * Unter /user/av_contents ist das "gibt es nicht" und kein Fehler. Ein Ordner, der da ist und sich nicht lesen lässt, bleibt ein Fehler - und überall sonst auch ein
 * verschwundener (Laufwerk abgezogen, Code-Prüfung 830 Nr. 1). Dazu der Puffer selbst (zugriff_medium_ausklingen). Aufruf: test_ordner_weg <leerer Arbeitsordner> */
#include "../../kern/sitzung.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static int fehler; static const char *W; static char weg_bei[4][200]; static int weg_n; static const char *verweigert; static int verweigert_ab;
static void pruefe(bool ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }
static antwort (*cwd_echt)(zugriff *z, arena *a, const char *pfad); static antwort (*liste_echt)(zugriff *z, arena *a, const char *pfad, kdliste *aus);
static antwort cwd_neu(zugriff *z, arena *a, const char *pfad)
{
    if (verweigert && !strcmp(pfad, verweigert) && verweigert_ab-- <= 0) return (antwort){ 550, "550 verweigert" };
    return cwd_echt(z, a, pfad);
}
static antwort liste_neu(zugriff *z, arena *a, const char *pfad, kdliste *aus)   /* "ist der Ordner da?" gelang eben noch - beim Lesen ist er weg */
{
    for (int i = 0; i < weg_n; i++) if (!strcmp(pfad, weg_bei[i])) { char p[1200]; snprintf(p, sizeof p, "%s%s", W, pfad); rmdir(p); weg_bei[i][0] = 0; }
    if (verweigert && !strcmp(pfad, verweigert)) return (antwort){ 550, "550 kaputt" };
    return liste_echt(z, a, pfad, aus);
}
static void leg(const char *p) { char q[1200]; snprintf(q, sizeof q, "%s%s", W, p); for (char *s = q + strlen(W) + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(q, 0755); *s = '/'; } mkdir(q, 0755); }
static void datei_an(const char *p) { char q[1200]; snprintf(q, sizeof q, "%s%s", W, p); FILE *f = fopen(q, "w"); if (f) { fputs("x", f); fclose(f); } }
static void weg(const char *p, int n) { char q[200]; snprintf(q, sizeof q, "%s", p); weg_n = n; for (int i = 0; i < n; i++) { snprintf(weg_bei[i], sizeof weg_bei[i], "%s", q); char *s = strrchr(q, '/'); if (s) *s = 0; } }
static int frage(sitzung *s, const char *p, bool streng) /* 1 da, 0 gibt es nicht, -1 Abbruch */
{
    volatile int r = -2;
    VERSUCHE { r = streng ? (s_liste(s, p, true) != NULL) : s_existiert(s, p); } FANGE { r = -1; } ENDE_VERSUCHE;
    return r;
}
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static char spaeter[2][1200]; static void *spaeter_faden(void *x) { (void)x; usleep(60000); unlink(spaeter[0]); rmdir(spaeter[1]); return NULL; }
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    W = argv[1]; arena *a = arena_neu(); datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true };
    zugriff *z = zugriff_datei(&o); cwd_echt = z->cwd; liste_echt = z->liste; z->cwd = cwd_neu; z->liste = liste_neu; sitzung *s = sitzung_neu(z, a);
    static const char *const ORT[2] = { "/user/av_contents/photo/APP/SPIEL/3fe", "/mnt/usb0/Spiele/SPIEL/3fe" };
    for (int q = 0; q < 2; q++) for (int n = 0; n <= 3; n++) {
        const char *d = a_fmt(a, "%s/bild.dat", ORT[q]); const int soll = n && q ? -1 : 0;
        leg(ORT[q]); weg(ORT[q], n); int r = frage(s, d, false); pruefe(r == soll, a_fmt(a, "%s: %d Ordner verschwinden beim Lesen, Datei darin: %d (soll %d)", ORT[q], n, r, soll));
        leg(ORT[q]); weg(ORT[q], n); r = frage(s, ORT[q], true); pruefe(r == (n ? soll : 1), a_fmt(a, "%s: %d verschwinden, Ordnerliste: %d", ORT[q], n, r));
    }
    weg_n = 0;
    for (int q = 0; q < 2; q++) for (int ab = 0; ab < 2; ab++) {   /* der Ordner steht weiter in der Liste darüber: verweigert (beim ersten oder erst beim zweiten Blick) */
        leg(ORT[q]); verweigert = ORT[q]; verweigert_ab = ab; int r = frage(s, a_fmt(a, "%s/bild.dat", ORT[q]), false), r2; verweigert_ab = ab; r2 = frage(s, ORT[q], true);
        pruefe(r == -1 && r2 == -1, a_fmt(a, "%s ist da, lässt sich nicht lesen (%d. Blick): bleibt ein Fehler (%d %d)", ORT[q], ab + 1, r, r2));
    }
    verweigert = NULL; pruefe(frage(s, ORT[0], false) == 1, "danach wieder lesbar: da");
    /* der Puffer */
    const char *O = a_fmt(a, "%s/user/av_contents/photo/APP/PUFFER/1aa", W), *b = a_fmt(a, "%s/20261201_000001_00000001.png", O), *v = a_fmt(a, "%s/vorschau.png", W); double t;
    leg("/user/av_contents/photo/APP/PUFFER/1aa"); datei_an("/user/av_contents/photo/APP/PUFFER/1aa/20261201_000002_00000002.png");
    t = ms(); zugriff_medium_ausklingen(b, v, 400); t = ms() - t; pruefe(t < 150, a_fmt(a, "Puffer: andere Aufnahme im Ordner, die eigene ist weg - geht gleich weiter (%.0f ms)", t));
    datei_an("/user/av_contents/photo/APP/PUFFER/1aa/20261201_000001_00000001.ext");
    t = ms(); zugriff_medium_ausklingen(b, v, 400); t = ms() - t; pruefe(t >= 390 && t < 2500, a_fmt(a, "Puffer: eigene Begleitdatei bleibt liegen - höchstens 0,4 s (%.0f ms)", t));
    unlink(a_fmt(a, "%s/20261201_000002_00000002.png", O)); snprintf(spaeter[0], sizeof spaeter[0], "%s/20261201_000001_00000001.ext", O); snprintf(spaeter[1], sizeof spaeter[1], "%s", O);
    pthread_t th; pthread_create(&th, NULL, spaeter_faden, NULL);
    t = ms(); zugriff_medium_ausklingen(b, v, 5000); t = ms() - t; struct stat st; const bool da = lstat(O, &st) == 0; pthread_join(th, NULL);
    pruefe(!da && t >= 40 && t < 3000, a_fmt(a, "Puffer: Sony räumt nach 60 ms auf - wartet so lange (%.0f ms) und nicht länger", t));
    leg("/user/av_contents/photo/APP/PUFFER/1ab"); datei_an("/vorschau.png.jpeg");
    t = ms(); zugriff_medium_ausklingen(a_fmt(a, "%s/user/av_contents/photo/APP/PUFFER/1ac/x.png", W), v, 200); t = ms() - t; pruefe(t >= 190, a_fmt(a, "Puffer: Vorschaubild noch da - wartet (%.0f ms)", t));
    printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
}
