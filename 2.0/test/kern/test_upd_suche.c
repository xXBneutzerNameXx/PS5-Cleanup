/* PS5 Cleanup 1.3 - Test für app/upd_suche.c (Update "Ja, ersetzen" findet die alte Programmdatei auch ohne Nachschauen).
 * Legt in argv[1] Testordner an und prüft Suche und Auswahl. Ausgabe: OK/FAIL-Zeilen, Rückgabewert 0 nur ohne FAIL.
 * Gebaut mit -DUPD_SUCHE_MAX_BYTE=300000 (Grenze für zu große Dateien prüfbar). */
#define _GNU_SOURCE
#include "../../app/upd_suche.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *KENN = "PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz";
static int fehler = 0;
static void pruefe(int ok, const char *was) { printf("%s %s\n", ok ? "OK  " : "FAIL", was); if (!ok) fehler++; }

/* Datei: elf = mit ELF-Kopf, kenn_bei = Position der Kennung (-1 = keine), groesse = Gesamtgröße */
static void datei(const char *p, int elf, long kenn_bei, long groesse)
{
    FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(2); }
    char *b = calloc(1, (size_t)groesse); if (!b) exit(2);
    if (elf) memcpy(b, "\x7f" "ELF", 4);
    if (kenn_bei >= 0) memcpy(b + kenn_bei, KENN, strlen(KENN));
    fwrite(b, 1, (size_t)groesse, f); fclose(f); free(b);
}
static int gleich_ende(const char *a, const char *ende) { size_t la = strlen(a), le = strlen(ende); return la >= le && !strcmp(a + la - le, ende); }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char A[512], B[512], C[512], D[512], P[1024];
    snprintf(A, sizeof A, "%s/usb", argv[1]); snprintf(B, sizeof B, "%s/data", argv[1]);
    snprintf(C, sizeof C, "%s/neuer", argv[1]); snprintf(D, sizeof D, "%s/gross", argv[1]);
    mkdir(argv[1], 0755); mkdir(A, 0755); mkdir(B, 0755); mkdir(C, 0755); mkdir(D, 0755);
    /* A: die laufende 1.3 (Kennung genau über der 64-KB-Grenze), eine ältere 1.2, eine ELF ohne Kennung, eine Verknüpfung, ein Text */
    snprintf(P, sizeof P, "%s/ps5cleanup_v1.3.elf", A); datei(P, 1, 65536 - 10, 200000);
    snprintf(P, sizeof P, "%s/ps5cleanup_v1.2.elf", A); datei(P, 1, 500, 100000);
    snprintf(P, sizeof P, "%s/fremd_cleanup.elf", A); datei(P, 1, -1, 50000);
    snprintf(P, sizeof P, "%s/text_cleanup.elf", A); datei(P, 0, 100, 5000);          /* Kennung, aber kein ELF-Kopf */
    snprintf(P, sizeof P, "%s/ps5cleanup_verkn.elf", A); if (symlink("ps5cleanup_v1.3.elf", P)) perror("symlink");
    snprintf(P, sizeof P, "%s/notiz.txt", A); datei(P, 0, 0, 200);
    snprintf(P, sizeof P, "%s/ganz_anders.elf", A); datei(P, 1, 10, 3000);           /* Kennung, aber "cleanup" fehlt im Namen */
    /* B: eine umbenannte Kopie ohne Versionsnummer, Großbuchstaben */
    snprintf(P, sizeof P, "%s/PS5Cleanup.ELF", B); datei(P, 1, 20, 4000);
    /* C: nur eine NEUERE Version */
    snprintf(P, sizeof P, "%s/ps5cleanup_v1.5.elf", C); datei(P, 1, 20, 4000);
    /* D: zu groß (Grenze im Test 300000) */
    snprintf(P, sizeof P, "%s/ps5cleanup_v1.3.elf", D); datei(P, 1, 100, 400000);

    char aus[1024]; int n;
    { const char *o[] = { A }; n = upd_eigene_elf_suchen(o, 1, KENN, "1.3", aus, sizeof aus);
      pruefe(n == 2, "nur echte PS5-Cleanup-Dateien gezählt (2: v1.3 und v1.2 - ohne Kennung, ohne ELF-Kopf, Verknüpfung, ohne \"cleanup\" nicht)");
      pruefe(gleich_ende(aus, "/usb/ps5cleanup_v1.3.elf"), "Kennung über der Lesegrenze erkannt, laufende Version 1.3 gewählt"); }
    { const char *o[] = { A }; upd_eigene_elf_suchen(o, 1, KENN, "1.4", aus, sizeof aus);
      pruefe(aus[0] == 0, "Version 1.4 läuft, nur v1.3/v1.2 da: keine gewählt (nie eine andere Version löschen)"); }
    { const char *o[] = { B }; upd_eigene_elf_suchen(o, 1, KENN, "1.3", aus, sizeof aus);
      pruefe(gleich_ende(aus, "/data/PS5Cleanup.ELF"), "einzige Datei ohne Versionsnummer (Großschreibung) gewählt"); }
    { const char *o[] = { C }; n = upd_eigene_elf_suchen(o, 1, KENN, "1.4", aus, sizeof aus);
      pruefe(n == 1 && aus[0] == 0, "nur eine NEUERE Version da: gefunden, aber nicht gewählt"); }
    { const char *o[] = { D }; n = upd_eigene_elf_suchen(o, 1, KENN, "1.3", aus, sizeof aus);
      pruefe(n == 0 && aus[0] == 0, "zu große Datei wird nicht gelesen"); }
    { const char *o[] = { A, A, "/gibt/es/nicht", NULL, "relativ" }; n = upd_eigene_elf_suchen(o, 5, KENN, "1.3", aus, sizeof aus);
      pruefe(n == 2 && gleich_ende(aus, "/usb/ps5cleanup_v1.3.elf"), "doppelter Ordner einmal, fehlende/leere/relative Ordner ohne Absturz"); }
    { const char *o[] = { B, A }; upd_eigene_elf_suchen(o, 2, KENN, "1.3", aus, sizeof aus);
      pruefe(gleich_ende(aus, "/usb/ps5cleanup_v1.3.elf"), "genaue Version vor einer Datei ohne Versionsnummer"); }
    { const char *o[] = { B, A }; upd_eigene_elf_suchen(o, 2, KENN, "1.4", aus, sizeof aus);
      pruefe(gleich_ende(aus, "/data/PS5Cleanup.ELF"), "keine genaue Version: die einzige ohne Versionsnummer"); }
    /* NEU 1.5 (Codex-Prüfung 592): Quelle für die ELF in der App - nur genau dieser Bau; ein anderer Bau derselben Version auf dem
     * USB-Laufwerk darf die passende Kopie (Payload Manager) nicht verdrängen */
    {
        char U[512], Q[512], R[1024]; snprintf(U, sizeof U, "%s/mnt/usb0", argv[1]); snprintf(Q, sizeof Q, "%s/pldmgr/payloads/local", argv[1]);
        snprintf(R, sizeof R, "%s/mnt", argv[1]); mkdir(R, 0755); mkdir(U, 0755);
        snprintf(R, sizeof R, "%s/pldmgr", argv[1]); mkdir(R, 0755); snprintf(R, sizeof R, "%s/pldmgr/payloads", argv[1]); mkdir(R, 0755); mkdir(Q, 0755);
        static const char BAU_A[] = "PS5CLEANUP-BAU Dec  2 2026 22:26:01\n", BAU_B[] = "PS5CLEANUP-BAU Dec  3 2026 15:55:00\n";
        FILE *f;
        snprintf(P, sizeof P, "%s/ps5cleanup_v1.5.elf", U); datei(P, 1, 30, 6000);
        f = fopen(P, "r+b"); fseek(f, 3000, SEEK_SET); fwrite(BAU_A, 1, strlen(BAU_A), f); fclose(f);
        snprintf(P, sizeof P, "%s/ps5cleanup_v1.5.elf", Q); datei(P, 1, 30, 6000);
        f = fopen(P, "r+b"); fseek(f, 5000, SEEK_SET); fwrite(BAU_B, 1, strlen(BAU_B), f); fclose(f);
        const char *o[] = { U, Q };
        upd_quelle_suchen(o, 2, KENN, "1.5", aus, sizeof aus);
        pruefe(gleich_ende(aus, "/mnt/usb0/ps5cleanup_v1.5.elf"), "Quelle ohne Bau-Vorgabe: USB-Laufwerk vor Payload Manager (wie bisher)");
        n = upd_quelle_bau_suchen(o, 2, KENN, "1.5", BAU_B, aus, sizeof aus);
        pruefe(n == 1 && gleich_ende(aus, "/pldmgr/payloads/local/ps5cleanup_v1.5.elf"), "Quelle mit Bau B: die Kopie im Payload Manager, nicht Bau A auf dem USB-Laufwerk");
        n = upd_quelle_bau_suchen(o, 2, KENN, "1.5", "PS5CLEANUP-BAU Dec  9 2026 09:00:00\n", aus, sizeof aus);
        pruefe(n == 0 && aus[0] == 0, "Quelle mit einem Bau, den es nirgends gibt: keine");
        n = upd_quelle_bau_suchen(o, 2, KENN, "1.5", BAU_A, aus, sizeof aus);
        pruefe(n == 1 && gleich_ende(aus, "/mnt/usb0/ps5cleanup_v1.5.elf"), "Quelle mit Bau A: die auf dem USB-Laufwerk");
        /* NEU 1.6 (PS5-Test 06.12.2026): genau dieser Bau unter einem anderen Namen (Browser: " (1)", eigener Name) wird trotzdem gefunden */
        static const char BAU_C[] = "PS5CLEANUP-BAU Dec  6 2026 20:08:00\n";
        snprintf(P, sizeof P, "%s/ps5cleanup_v1.6_entwicklung (1).elf", U); datei(P, 1, 30, 6000);
        f = fopen(P, "r+b"); fseek(f, 4000, SEEK_SET); fwrite(BAU_C, 1, strlen(BAU_C), f); fclose(f);
        n = upd_quelle_bau_suchen(o, 2, KENN, "1.5", BAU_C, aus, sizeof aus);
        pruefe(n == 1 && gleich_ende(aus, "/mnt/usb0/ps5cleanup_v1.6_entwicklung (1).elf"), "Quelle mit Bau C unter fremdem Namen: trotzdem gefunden");
        n = upd_quelle_bau_suchen(o, 2, KENN, "1.5", BAU_A, aus, sizeof aus);
        pruefe(n == 1 && gleich_ende(aus, "/mnt/usb0/ps5cleanup_v1.5.elf"), "Bau A weiter eindeutig, die Datei mit Bau C stört nicht");
        /* Codex 614: zwei Kopien von Bau C unter fremden Namen, eine abgeschnitten (kleiner) - die größere wird genommen */
        snprintf(P, sizeof P, "%s/ps5cleanup_v1.6_kurz.elf", Q); datei(P, 1, 30, 5000);
        f = fopen(P, "r+b"); fseek(f, 4000, SEEK_SET); fwrite(BAU_C, 1, strlen(BAU_C), f); fclose(f);
        n = upd_quelle_bau_suchen(o, 2, KENN, "1.5", BAU_C, aus, sizeof aus);
        pruefe(n == 2 && gleich_ende(aus, "/mnt/usb0/ps5cleanup_v1.6_entwicklung (1).elf"), "zwei Kopien von Bau C: die größere (vollständige)");
    }
    /* Auswahl direkt (Liste aus dem Nachschauen) */
    { const char *l[] = { "/data/ps5cleanup_v1.3.elf", "/mnt/usb0/ps5cleanup_v1.3.elf" };
      pruefe(upd_alte_waehlen(l, 2, "1.3") == 1, "USB-Laufwerk vor interner Kopie"); }
    { const char *l[] = { "/user/data/pldmgr/payloads/repo/ps5cleanup@x/ps5cleanup_v1.3.elf" };
      pruefe(upd_alte_waehlen(l, 1, "1.3") == -1, "Kopie des Payload Managers wird nie gewählt"); }
    { const char *l[] = { "/mnt/usb0/ps5cleanup_v1.1.elf", "/mnt/usb0/ps5cleanup_v1.2.elf" };
      pruefe(upd_alte_waehlen(l, 2, "1.3") == -1, "mehrere fremde Versionen: keine (vorher nahm 1.2 die erste)"); }
    { const char *l[] = { "/mnt/usb0/ps5cleanup.elf", "/data/ps5cleanup.elf" };
      pruefe(upd_alte_waehlen(l, 2, "1.3") == -1, "zwei Dateien ohne Versionsnummer: keine (nicht eindeutig)"); }
    { const char *l[] = { "/data/homebrew/PS5Cleanup", "/mnt/usb0/PS5-Cleanup-Test_v1.0.7.elf" };
      pruefe(upd_alte_waehlen(l, 2, "1.3") == -1, "Ordner und alte Test-Datei mit Versionsnummer: keine"); }
    /* NEU 1.3: "Neu in x" aus den Release-Notes (upd_neu_punkte) - Aufbau wie die Release-Notes von 1.2 */
    {
        static const char RN[] =
            "## Changelog 1.2\n\n"
            "- **Behoben \xE2\x80\x93 Firmware 13.x:** Auf Firmware 13.x scheiterte das L\xC3\xB6schen bisher mit \xE2\x80\x9E" "Bad file descriptor\". Jetzt nicht mehr.\n"
            "- **Sicherheit:** Vor dem L\xC3\xB6schen wird gepr\xC3\xBC" "ft.\n"
            "* Ohne \xC3\x9C" "berschrift mit `Code`, [Link](https://example.org) und Emoji \xF0\x9F\x99\x8F\xEF\xB8\x8F fertig\n\n"
            "**Browser-Bedienung:** meist `http://<PS5-IP>:9100`.\n\n"
            "### Welche Datei?\n- **`ps5cleanup_v1.2.elf`** \xE2\x80\x93 die eine Datei\n\n---\n\n"
            "\xF0\x9F\x87\xAC\xF0\x9F\x87\xA7 **In short:** Deleting on firmware 13.x used to fail with \"Bad file descriptor\". Fixed in 1.2 \xE2\x80\x93 like on 12.x. Thanks! \xF0\x9F\x99\x8F\n";
        char a[6][UPD_NEU_LAENGE]; int n;
        n = upd_neu_punkte(RN, UPD_NEU_TITEL, a, 6);
        pruefe(n == 3, "Neu: drei Punkte aus der ERSTEN Aufzählung (nicht \"Welche Datei?\")");
        pruefe(n >= 1 && !strcmp(a[0], "Behoben \xE2\x80\x93 Firmware 13.x"), "Neu: fette Überschrift ohne Doppelpunkt");
        pruefe(n >= 2 && !strcmp(a[1], "Sicherheit"), "Neu: zweite Überschrift");
        pruefe(n >= 3 && !strcmp(a[2], "Ohne \xC3\x9C" "berschrift mit Code, Link und Emoji fertig"), "Neu: Punkt ohne Überschrift ganz - ohne `, Link-Adresse und Emoji");
        n = upd_neu_punkte(RN, UPD_NEU_TITEL, a, 2);
        pruefe(n == 2, "Neu: höchstens max Punkte");
        n = upd_neu_punkte(RN, UPD_NEU_GANZ, a, 6);
        pruefe(n == 3 && strstr(a[0], "Behoben \xE2\x80\x93 Firmware 13.x: Auf Firmware") == a[0] && strstr(a[0], "Jetzt nicht mehr."), "Neu (Protokoll): ganzer Punkt samt Überschrift");
        n = upd_neu_punkte(RN, UPD_NEU_EN, a, 6);
        pruefe(n == 3, "Neu (englisch): drei Sätze aus \"In short\"");
        pruefe(n >= 1 && !strcmp(a[0], "Deleting on firmware 13.x used to fail with \"Bad file descriptor\"."), "Neu (englisch): erster Satz ganz, Satzende nach Anführungszeichen");
        pruefe(n >= 3 && !strcmp(a[2], "Thanks!"), "Neu (englisch): Emoji am Ende weg");
        pruefe(upd_neu_punkte("Nur Text.\n\nKeine Aufz\xC3\xA4hlung.", UPD_NEU_TITEL, a, 6) == 0, "Neu: ohne Aufzählung keine Punkte");
        pruefe(upd_neu_punkte("- Punkt", UPD_NEU_EN, a, 6) == 0, "Neu (englisch): ohne \"In short\" keine Punkte");
        pruefe(upd_neu_punkte(NULL, UPD_NEU_TITEL, a, 6) == 0 && upd_neu_punkte("", UPD_NEU_TITEL, a, 6) == 0, "Neu: kein Text ohne Absturz");
        static char lang[3000]; strcpy(lang, "- "); for (int i = 0; i < 900; i++) strcat(lang, "\xC3\xA4");   /* 900 x "ä" (je 2 Bytes) */
        n = upd_neu_punkte(lang, UPD_NEU_TITEL, a, 6);
        size_t l = n ? strlen(a[0]) : 0;
        pruefe(n == 1 && l > 300 && l < UPD_NEU_LAENGE && l % 2 == 0, "Neu: zu langer Punkt gekürzt, nie mitten in einem Zeichen");
        pruefe(upd_neu_punkte("- **Fett ohne Ende\n- zweiter", UPD_NEU_TITEL, a, 6) == 2 && !strcmp(a[0], "Fett ohne Ende"), "Neu: offenes ** ohne Absturz");
        /* NEU 1.7 (da_Chris86 08.12.2026): Aufbau wie die Release-Notes von 1.6 - vorne die Downloads, die Neuerungen unter "### New in 1.6" */
        static const char *RN16 = "**PS5 Cleanup 1.6** \xE2\x80\x93 a stability update.\n\nThere are three downloads:\n"
            "- **`ps5cleanup_v1.6.elf`** \xE2\x80\x93 works on its own.\n- **`PS5-Cleanup-1.6.zip`** \xE2\x80\x93 the same ELF plus guides.\n\n"
            "**Updating from 1.5:** load the ELF once.\n\n### New in 1.6\n\n**New**\n- **Start the new version right away:** after the update.\n"
            "- **ShadowMount+ backports:** each backport is an entry.\n\n**Improved**\n- **Every deleted entry is checked again:** text.\n\n"
            "### Safety\n- **Not this one:** text\n";
        n = upd_neu_punkte(RN16, UPD_NEU_TITEL, a, 6);
        pruefe(n == 3 && !strcmp(a[0], "Start the new version right away") && !strcmp(a[1], "ShadowMount+ backports") && !strcmp(a[2], "Every deleted entry is checked again"),
               "Neu (1.6): die Punkte unter \"New in\" (auch nach **Improved**), nicht die Downloads und nicht der Abschnitt danach");
        static const char *RN16B = "### New in 1.6\n\n**New**\n- **Start right away:** x\n\n**Known limitations**\n- **Not new:** y\n\n---\n\n"
            "### Neu in 1.6\n\n**Neu**\n- **Direkt starten:** x\n- **Zweiter Punkt:** z\n\n**Bekannte Grenzen**\n- **Nicht neu:** y\n";
        n = upd_neu_punkte(RN16B, UPD_NEU_TITEL, a, 6);
        pruefe(n == 2 && !strcmp(a[0], "Direkt starten") && !strcmp(a[1], "Zweiter Punkt"), "Neu (Prüfung 641): Deutsch nimmt \"Neu in\", ohne \"Bekannte Grenzen\"");
        n = upd_neu_punkte(RN16B, UPD_NEU_TITEL_EN, a, 6);
        pruefe(n == 1 && !strcmp(a[0], "Start right away"), "Neu (Prüfung 641): Englisch nimmt \"New in\", ohne \"Known limitations\"");
        n = upd_neu_punkte(RN16B, UPD_NEU_GANZ_EN, a, 6);
        pruefe(n == 1 && strstr(a[0], "Start right away") == a[0] && strlen(a[0]) > strlen("Start right away"), "Neu (Prüfung 643): Protokoll in den übrigen Sprachen - ganzer Punkt aus \"New in\"");
        n = upd_neu_punkte(RN16B, UPD_NEU_GANZ, a, 6);
        pruefe(n == 2 && strstr(a[0], "Direkt starten") == a[0], "Neu (Prüfung 643): Protokoll Deutsch - ganze Punkte aus \"Neu in\"");
        pruefe(upd_neu_punkte("- **`a.elf`** \xE2\x80\x93 Datei\n\n- **Behoben:** x\n", UPD_NEU_TITEL, a, 6) == 1 && !strcmp(a[0], "Behoben"),
               "Neu: ohne \"New in\" zählen Download-Punkte (**`Datei`**) nicht");
    }
    printf("ZUSAMMEN: %d Fehler\n", fehler);
    return fehler ? 1 : 0;
}
