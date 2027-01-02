/* PS5 Cleanup 2.1 - NEU 31.12.2026 (G1, #3668: ein USB-Ordner mit 10.883 Einträgen brauchte 43,9 s): in großen USB-Ordnern fragt das Nachschauen nicht mehr
 * jeden Eintrag einzeln ab; die Größe einer Datei kommt erst, wenn sie jemand braucht. Hier: gleiche Liste, gleiche Größen, wie viele einzelne Fragen.
 * Nur nachgebildete Dateisysteme - nie eine PS5.   test_usbliste <w> liste | suche */
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static arena *A0; static const char *W; static int fehler;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static void datei_an(const char *p, int n) { FILE *f = fopen(VERB(A0, W, p), "wb"); if (!f) { printf("FAIL %s nicht angelegt\n", p); fehler++; return; } for (int i = 0; i < n; i++) fputc('x', f); fclose(f); }
static zugriff *neu(void) { static datei_optionen o; memset(&o, 0, sizeof o); o.wurzel = W; o.sortiert = true; return zugriff_datei(&o); }
static void zahlen(long *direkt, long *einzeln)   /* aus der Protokollzeile - sie muss es auch dem Nutzer-Protokoll sagen */
{
    char z[2000]; *direkt = *einzeln = 0; if (!zugriff_mess_zeile(0, z, sizeof z)) return;
    const char *p = strstr(z, "große USB-Ordner: "); if (p) sscanf(p + strlen("große USB-Ordner: "), "%ld Einträge direkt, %ld einzeln", direkt, einzeln);
}
static void schreib_nichts(void *c, const char *z) { (void)c; (void)z; }
static dliste *lies(sitzung *s, const char *p, bool spaeter, long *d, long *e)
{
    zugriff_messen(true); zugriff_groessen_spaeter(true); zugriff_groessen_spaeter(spaeter); dliste *l = s_liste(s, p, true); zahlen(d, e); zugriff_messen(false); return l;
}
static void vergleich(sitzung *s, const char *p, int soll_offen, const char *was)
{
    long d0, e0, d1, e1; dliste *alt = lies(s, p, false, &d0, &e0), *nu = lies(s, p, true, &d1, &e1);
    bool gleich = alt && nu && alt->n == nu->n, gr = gleich; int offen = 0;
    for (int i = 0; gleich && i < alt->n; i++) gleich = !strcmp(alt->e[i].name, nu->e[i].name) && alt->e[i].ist_ordner == nu->e[i].ist_ordner && alt->e[i].ist_link == nu->e[i].ist_link;
    for (int i = 0; gleich && i < alt->n; i++) if (!alt->e[i].ist_ordner && !alt->e[i].ist_link) {
        if (nu->e[i].gr_ == GROESSE_OFFEN) offen++;
        if (alt->e[i].gr_ == GROESSE_OFFEN || S_GR(s, VERB(A0, p, "/", nu->e[i].name), &nu->e[i]) != alt->e[i].gr_ || nu->e[i].gr_ != alt->e[i].gr_) gr = false;
    }
    pruefe(gleich, a_fmt(A0, "%s: dieselben %d Einträge, Ordner und Verknüpfungen wie einzeln abgefragt", was, alt ? alt->n : -1));
    pruefe(gleich && gr, a_fmt(A0, "%s: jede Größe stimmt, wenn sie gebraucht wird", was));
    pruefe(offen == soll_offen, a_fmt(A0, "%s: %d Dateien ohne einzelne Abfrage (erwartet %d; Protokoll: %ld direkt, %ld einzeln)", was, offen, soll_offen, d1, e1));
    pruefe(d0 == 0 && e0 == 0, a_fmt(A0, "%s: außerhalb des Nachschauens immer vollständig", was));
}
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    setvbuf(stdout, NULL, _IOLBF, 0); A0 = arena_neu(); W = argv[1];
    if (!strcmp(argv[2], "suche")) {   /* ganze Suche: alle Zeilen - lauf_lesefrist.sh vergleicht zwei Läufe */
        kern *k = kern_neu(neu());
        VERSUCHE { kern_suche_funde(k); } FANGE { printf("FAIL Suche: %s\n", ausn_text); return 1; } ENDE_VERSUCHE;
        for (int i = 0; i < k->Funde.n; i++) { eintrag *f = k->Funde.e[i]; printf("%s", kern_zeile(A0, f)); for (int j = 0; j < f->PfadeBasis.n; j++) printf("|%s", f->PfadeBasis.e[j]); printf("\n"); }
        return 0;
    }
    const int N = 300, O = 40;
    mkdir(VERB(A0, W, "/mnt"), 0755); mkdir(VERB(A0, W, "/mnt/usb0"), 0755); mkdir(VERB(A0, W, "/mnt/usb0/Gross"), 0755); mkdir(VERB(A0, W, "/mnt/usb0/Klein"), 0755);
    mkdir(VERB(A0, W, "/user"), 0755); mkdir(VERB(A0, W, "/user/data"), 0755); mkdir(VERB(A0, W, "/user/data/Gross"), 0755);
    for (int i = 0; i < N; i++) { datei_an(a_fmt(A0, "/mnt/usb0/Gross/bild_%03d.png", (i * 37) % N), i % 50); datei_an(a_fmt(A0, "/user/data/Gross/d%03d", i), i % 5); }
    for (int i = 0; i < O; i++) mkdir(VERB(A0, W, a_fmt(A0, "/mnt/usb0/Gross/Ordner %02d", i)), 0755);
    datei_an("/mnt/usb0/Gross/Spiel.pkg", 777); datei_an("/mnt/usb0/Gross/a\x01" "b", 3); for (int i = 0; i < 20; i++) datei_an(a_fmt(A0, "/mnt/usb0/Klein/k%02d", i), i);
    if (symlink("bild_001.png", VERB(A0, W, "/mnt/usb0/Gross/zeiger")) != 0) pruefe(false, "Verknüpfung angelegt");
    sitzung *s = sitzung_neu(neu(), A0);
    vergleich(s, "/mnt/usb0/Gross", N + 1, "großer USB-Ordner");
    vergleich(s, "/mnt/usb0/Klein", 0, "kleiner USB-Ordner");
    vergleich(s, "/user/data/Gross", 0, "großer Ordner auf der Konsole");
    long d, e; (void)lies(s, "/mnt/usb0/Gross", true, &d, &e);
    pruefe(d == N + O + 2 && e == 1, a_fmt(A0, "nur die Verknüpfung wird einzeln abgefragt (%ld direkt, %ld einzeln)", d, e));
    /* zwischen Liste und Frage verschwunden: nie 0 Byte (gälte als leerer Rest), nie ein Absturz */
    dliste *l = lies(s, "/mnt/usb0/Gross", true, &d, &e); datei *x = NULL; for (int i = 0; i < l->n; i++) if (!strcmp(l->e[i].name, "Spiel.pkg")) x = &l->e[i];
    unlink(VERB(A0, W, "/mnt/usb0/Gross/Spiel.pkg"));
    pruefe(x && S_GR(s, "/mnt/usb0/Gross/Spiel.pkg", x) == -1 && S_GR0(s, "/mnt/usb0/Gross/Spiel.pkg", x) == 0, "inzwischen verschwundene Datei: Größe nicht feststellbar statt 0");
    /* Prüfung 799 P2: nennt das Dateisystem die Art falsch, fällt es an den ersten Einträgen auf - dann wird wieder alles einzeln abgefragt */
    setenv("TEST_LISTE_ART_FALSCH", "1", 1); vergleich(s, "/mnt/usb0/Gross", 0, "Art der Einträge falsch");
    { char z[2000]; (void)lies(s, "/mnt/usb0/Gross", true, &d, &e); (void)zugriff_mess_zeile(0, z, sizeof z); pruefe(strstr(z, "Art der Einträge stimmt nicht") != NULL, a_fmt(A0, "das steht auch im Protokoll (%s)", z)); }
    unsetenv("TEST_LISTE_ART_FALSCH");
    /* ... und mit Mitschnitt (Testfassung an der Konsole) geht derselbe Weg, jede Art wird nachgeprüft und jede Größe steht im Mitschnitt */
    sitzung *m = sitzung_neu(zugriff_mitschnitt(neu(), schreib_nichts, NULL), A0); dliste *lm = lies(m, "/mnt/usb0/Gross", true, &d, &e); int offen = 0; for (int i = 0; i < lm->n; i++) offen += lm->e[i].gr_ == GROESSE_OFFEN;
    { char z[2000]; (void)zugriff_mess_zeile(0, z, sizeof z); pruefe(offen == 0 && d == N + O + 1 && strstr(z, a_fmt(A0, "%d geprüft, 0 falsch", N + O + 1)) != NULL, a_fmt(A0, "Mitschnitt: schneller Weg, alles nachgeprüft, keine Größe offen (%d offen; %s)", offen, z)); }
    /* Prüfung 800 P3: eine falsch als Ordner genannte Datei hinter der Stichprobe - die Testfassung berichtigt ihn, und ab da wird wieder einzeln abgefragt */
    setenv("TEST_LISTE_ART_FALSCH", "2", 1); lm = lies(m, "/mnt/usb0/Gross", true, &d, &e); int ord = 0; for (int i = 0; i < lm->n; i++) ord += lm->e[i].ist_ordner;
    { char z[2000]; (void)zugriff_mess_zeile(0, z, sizeof z); pruefe(ord == O && strstr(z, "1 falsch") && strstr(z, "wieder einzeln"), a_fmt(A0, "Mitschnitt: falsche Art gefunden und berichtigt (%d Ordner; %s)", ord, z)); }
    unsetenv("TEST_LISTE_ART_FALSCH");
    zugriff_groessen_spaeter(false);
    printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
}
