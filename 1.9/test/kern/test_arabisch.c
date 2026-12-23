/* NEU 1.9 (Arabisch): prüft app/arabisch.h am PC - Formen der Buchstaben, Lam-Alif, Richtung gemischter Texte, Spiegeln von Klammern,
 * unveränderte Texte ohne Arabisch. Erwartet wird jeweils die Folge, die von links nach rechts gezeichnet werden muss. Läuft in WSL. */
#include "../../app/arabisch.h"
#include <stdio.h>
enum { SP_DE_T = 0, SP_RU = 7, SP_PL = 8 }; static int SP_SPRACHE;   /* NEU 1.9 (Prüfung 722): app/mehrzahl.h braucht nur diese beiden */
#include "../../app/mehrzahl.h"

static int fehler;
static void pruefe(int ok, const char *was) { printf("%s %s\n", ok ? "OK  " : "FAIL", was); if (!ok) fehler++; }
static void cps(const char *t, uint32_t *a, int *n) { const unsigned char *p = (const unsigned char *)t; *n = 0; while (*p) a[(*n)++] = ar_lesen(&p); }
static int gleich(const char *ist, const uint32_t *soll, int sn)
{
    uint32_t a[600]; int n; cps(ist, a, &n);
    if (n != sn) { printf("     Länge %d statt %d\n", n, sn); goto zeigen; }
    for (int i = 0; i < n; i++) if (a[i] != soll[i]) goto zeigen;
    return 1;
zeigen:
    printf("     ist:  ");
    for (int i = 0; i < n; i++) printf("%04X ", (unsigned)a[i]);
    printf("\n     soll: ");
    for (int i = 0; i < sn; i++) printf("%04X ", (unsigned)soll[i]);
    printf("\n");
    return 0;
}
#define G(t, ...) do { static const uint32_t s_[] = { __VA_ARGS__ }; char p_[2048]; pruefe(gleich(ar_anzeige(t, p_, sizeof p_), s_, (int)(sizeof s_ / sizeof s_[0])), t); } while (0)

int main(void)
{
    char p[2048];
    puts("== ohne Arabisch: unverändert, derselbe Zeiger");
    const char *d = "Löschen – 1.9 (PS5)"; pruefe(ar_anzeige(d, p, sizeof p) == d, "deutscher Text");
    const char *e = "日本語 テスト"; pruefe(ar_anzeige(e, p, sizeof p) == e, "japanischer Text");
    pruefe(ar_anzeige(NULL, p, sizeof p) == NULL, "NULL");

    puts("== Formen je Stellung");
    G("بيت", 0xFE96, 0xFEF4, 0xFE91);                           /* ba Anfang, ya Mitte, ta Ende - von links gezeichnet umgedreht */
    G("ب", 0xFE8F);                                              /* allein */
    G("دار", 0xFEAD, 0xFE8D, 0xFEA9);                           /* dal und alif verbinden nicht nach links: alle drei allein */
    G("لا", 0xFEFB);                                             /* Lam-Alif allein */
    G("سلام", 0xFEE1, 0xFEFC, 0xFEB3);                          /* sin Anfang, Lam-Alif am Ende, mim allein */
    G("ـبـ", 0x0640, 0xFE92, 0x0640);                           /* Tatweel verbindet beidseitig */
    G("بَيت", 0xFE96, 0xFEF4, 0x064E, 0xFE91);                  /* Vokalzeichen stört das Verbinden nicht */

    puts("== Richtung");
    G("افتح PS5 Cleanup", 'P', 'S', '5', ' ', 'C', 'l', 'e', 'a', 'n', 'u', 'p', ' ', 0xFEA2, 0xFE98, 0xFED3, 0xFE8D);
    G("الإصدار 1.9", '1', '.', '9', ' ', 0xFEAD, 0xFE8D, 0xFEAA, 0xFEBB, 0xFEF9, 0xFE8D);   /* Lam-Alif nach Alif: allein */
    G("Spiel: سلام", 0xFEE1, 0xFEFC, 0xFEB3, ' ', ':', 'S', 'p', 'i', 'e', 'l');   /* 1.9: Absatz von rechts nach links, sobald Arabisch vorkommt (wie der Browser) */
    G("حجم 181 bytes", 'b', 'y', 't', 'e', 's', ' ', '1', '8', '1', ' ', 0xFEE2, 0xFEA0, 0xFEA3);   /* Zahl nach Arabisch: eigenes Stück (Unicode-Verfahren) */
    G("حجم 290,6 GB", 'G', 'B', ' ', '2', '9', '0', ',', '6', ' ', 0xFEE2, 0xFEA0, 0xFEA3);
    G("(دار)", '(', 0xFEAD, 0xFE8D, 0xFEA9, ')');                 /* Klammern gespiegelt: die öffnende steht rechts */
    G("دار /data/homebrew", '/', 'd', 'a', 't', 'a', '/', 'h', 'o', 'm', 'e', 'b', 'r', 'e', 'w', ' ', 0xFEAD, 0xFE8D, 0xFEA9);
    G("افتح PS5 Cleanup.", '.', 'P', 'S', '5', ' ', 'C', 'l', 'e', 'a', 'n', 'u', 'p', ' ', 0xFEA2, 0xFE98, 0xFED3, 0xFE8D);   /* Satzpunkt am Satzende = links */
    G("تم 50%", '5', '0', '%', ' ', 0xFEE2, 0xFE97);
    G("دار /data/x/", '/', 'd', 'a', 't', 'a', '/', 'x', '/', ' ', 0xFEAD, 0xFE8D, 0xFEA9);
    /* 1.9 (Konsolentest 14.12.2026): Ziffern vor und ™ hinter einem lateinischen Namen bleiben am Namen */
    G("دار 00000000PREORDER", '0', '0', '0', '0', '0', '0', '0', '0', 'P', 'R', 'E', 'O', 'R', 'D', 'E', 'R', ' ', 0xFEAD, 0xFE8D, 0xFEA9);
    G("دار DRIVECLUB™", 'D', 'R', 'I', 'V', 'E', 'C', 'L', 'U', 'B', 0x2122, ' ', 0xFEAD, 0xFE8D, 0xFEA9);

    puts("== Klammerpaare (Sichtprüfung 22.12.2026)");
    G("X (AB) ب", 0xFE8F, ' ', 'X', ' ', '(', 'A', 'B', ')');      /* "(AB)" hinter lateinischem Wort bleibt ganz beim lateinischen Stück */
    G("ب (ت) ب", 0xFE8F, ' ', '(', 0xFE95, ')', ' ', 0xFE8F);      /* arabisch in der Klammer: Klammern laufen mit (gespiegelt) */

    puts("== pl/ru: Wortform nach Zahlen (app/mehrzahl.h, Prüfung 722)");
    { struct { int sp; const char *ein, *aus; } F[] = {
        { SP_PL, "2 bajtów · 3 pozycji · 12 pozycji · 22 pozycji · 1 pozycji · 21 pozycji · 5 plików", "2 bajty · 3 pozycje · 12 pozycji · 22 pozycje · 1 pozycja · 21 pozycji · 5 plików" },
        { SP_PL, "razem 642 bajtów, z 3 pozycji, 1 022 pozycji, 2,5 plików, 3 pozycjibla, PS5 gier", "razem 642 bajty, z 3 pozycji, 1 022 pozycje, 2,5 plików, 3 pozycjibla, PS5 gier" },
        { SP_RU, "21 записей, 2 файлов, 11 файлов, 3 байт, 2 из 4 записей, 1 записей, 101 игр, 46 000 элементов", "21 запись, 2 файла, 11 файлов, 3 байта, 2 из 4 записей, 1 запись, 101 игра, 46 000 элементов" },
        { SP_DE_T, "2 Einträge", "2 Einträge" } };
      for (size_t i = 0; i < sizeof F / sizeof F[0]; i++) { char b[512]; SP_SPRACHE = F[i].sp; const char *r = mz_anzeige(F[i].ein, b, sizeof b);
          if (strcmp(r, F[i].aus)) { printf("     ist:  %s\n     soll: %s\n", r, F[i].aus); }
          pruefe(!strcmp(r, F[i].aus), F[i].ein); }
      char klein[6]; SP_SPRACHE = SP_PL; const char *e = "2 bajtów"; pruefe(mz_anzeige(e, klein, sizeof klein) == e, "Puffer zu klein: unverändert");
      SP_SPRACHE = 0; }

    puts("== Grenzen");
    char lang[3000]; size_t o = 0; for (int i = 0; i < 600; i++) { lang[o++] = (char)0xD8; lang[o++] = (char)0xA8; } lang[o] = 0;
    pruefe(ar_anzeige(lang, p, sizeof p) == lang, "zu lang: unverändert");
    char klein[8]; pruefe(ar_anzeige("بيت", klein, sizeof klein) != klein, "Puffer zu klein: nicht abgeschnitten");

    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
