/* NEU 1.5 (Arbeitsplan Punkt 7): Versionen vergleichen und aus einer Programmdatei lesen (app/version_vgl.h) */
#include <stdio.h>
#include <string.h>
#include "../../app/version_vgl.h"
static int ok = 0, fail = 0;
static void p(int b, const char *t) { printf("%s %s\n", b ? "OK  " : "FAIL", t); if (b) ok++; else fail++; }
int main(void)
{
    p(version_vgl("1.5", "1.4") == 1, "1.5 neuer als 1.4");
    p(version_vgl("1.4", "1.5") == -1, "1.4 aelter als 1.5");
    p(version_vgl("1.5", "1.5") == 0, "1.5 gleich 1.5");
    p(version_vgl("1.5", "1.5.0") == 0, "1.5 gleich 1.5.0");
    p(version_vgl("1.5.1", "1.5") == 1, "1.5.1 neuer als 1.5");
    p(version_vgl("1.10", "1.9") == 1, "1.10 neuer als 1.9 (Zahl, nicht Text)");
    p(version_vgl("2.0", "1.10.3") == 1, "2.0 neuer als 1.10.3");
    p(version_vgl("", "1.4") == -1, "ohne Nummer aelter als 1.4");
    p(version_vgl("0", "") == 0, "0 gleich leer");
    p(version_vgl("1.5 TESTLAUF", "1.5") == 0, "Zusatz nach der Nummer zaehlt nicht");
    char v[32];
    const char d1[] = "\x7f" "ELF....PS5CLEANUP-VERSION 1.5\n....";
    version_aus_daten(d1, sizeof d1 - 1, v, sizeof v); p(!strcmp(v, "1.5"), "Marke gefunden: 1.5");
    const char d2[] = "\x7f" "ELF....PS5 Cleanup 1.4 ...";
    version_aus_daten(d2, sizeof d2 - 1, v, sizeof v); p(v[0] == 0, "ohne Marke: leer (1.4)");
    const char d3[] = "PS5CLEANUP-VERSION \nPS5CLEANUP-VERSION 1.6.2\n";
    version_aus_daten(d3, sizeof d3 - 1, v, sizeof v); p(!strcmp(v, "1.6.2"), "leere Marke uebersprungen, naechste gilt");
    const char d4[] = "xxPS5CLEANUP-VERSION 1.5";   /* Marke am Ende eines Lesestücks ohne Zeilenende: könnte abgeschnitten sein */
    version_aus_daten(d4, sizeof d4 - 1, v, sizeof v); p(v[0] == 0, "abgeschnittene Marke am Stueckende zaehlt nicht");
    const char d5[] = "xxPS5CLEANUP-VERSION 1";   /* "1" von "1.5" - darf nicht als 1 gelesen werden */
    version_aus_daten(d5, sizeof d5 - 1, v, sizeof v); p(v[0] == 0, "\"1\" am Stueckende nicht als Version 1");
    char k[3]; version_aus_daten(d1, sizeof d1 - 1, k, sizeof k); p(!strcmp(k, "1."), "kurzer Puffer wird nicht ueberschrieben");
    printf("ERGEBNIS OK=%d FAIL=%d\n", ok, fail);
    return fail != 0;
}
