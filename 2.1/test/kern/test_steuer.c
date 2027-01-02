/* PS5 Cleanup - NEU 1.9 (Rückmeldung #2308, 18.12.2026): Namen mit Steuerzeichen beim Löschen eines Ordners unter /user/data
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *
 *   test_steuer <hier>   Testbaum in <hier>/w (lauf_steuer.sh legt ihn an; darin wird gelöscht)
 *
 * Erwartung: eine gewöhnliche Datei mit Steuerzeichen im Namen in einem App-Ordner unter /user/data geht mit dem Ordner weg (Sandro Store:
 * ImageCache/covers). Ein Ordner, eine Verknüpfung oder ein Spiel-Abbild mit Steuerzeichen bleibt wie bisher stehen (Codex-Prüfung
 * 202/203/324) - mit Grund im Protokoll. Außerhalb von /user/data (USB-Laufwerk) bleibt auch die Datei.
 */
#include "../../kern/kern.h"
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static arena *A0; static const char *W; static kern *K;
static sliste prot;
/* Meldungen kommen auch aus Fäden des Kerns (Größen zählen) - darum mit Sperre (Gesamttest 18.12.2026: Absturz beim gleichzeitigen Anhängen) */
static pthread_mutex_t prot_m = PTHREAD_MUTEX_INITIALIZER;
static void melde_log(void *c, const char *t) { (void)c; const char *k = a_kopie(A0, t ? t : ""); pthread_mutex_lock(&prot_m); sl_add(A0, &prot, k); pthread_mutex_unlock(&prot_m); }
static bool da(const char *p) { struct stat st; return lstat(VERB(A0, W, p), &st) == 0; }
static bool fw(void *c, const char *text, const char *t, const char *s, const char *g) { (void)c; (void)text; (void)t; (void)s; (void)g; return true; }
static const char *ft(void *c, const char *text, const char *t) { (void)c; (void)text; (void)t; return "LÖSCHEN"; }
static bool prot_hat(const char *s) { bool r = false; pthread_mutex_lock(&prot_m); for (int i = 0; i < prot.n && !r; i++) if (strstr(prot.e[i], s)) r = true; pthread_mutex_unlock(&prot_m); return r; }

/* neu suchen, den Eintrag mit genau diesem Pfad allein wählen und löschen */
static bool loeschen(const char *p)
{
    datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = melde_log;
    volatile int fe = 0;
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("FAIL Suche: %s\n", ausn_text); fe = 1; } ENDE_VERSUCHE;
    if (fe) { fehler++; return false; }
    eintrag *g = NULL;
    for (int i = 0; i < K->Funde.n && !g; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false; for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], p)) g = f; }
    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
    if (!g) { printf("FAIL kein Eintrag mit dem Pfad %s\n", p); fehler++; return false; }
    pthread_mutex_lock(&prot_m); prot = (sliste){0}; pthread_mutex_unlock(&prot_m);
    /* static: Fäden des Kerns (Größen zählen) melden sich auch nach dem Löschen noch über a/ui - lokale Variablen wären dann schon weg
     * (Gesamttest 18.12.2026, AddressSanitizer: stack-use-after-return in Faden T2; das war der Absturz in Fall 2/3) */
    static ablauf a; static ablauf_ui ui; ui = (ablauf_ui){ .frage_wahl = fw, .frage_text = ft }; ablauf_init(&a, K, &ui);
    ablauf_eintrag_setzen(&a, g, true);
    ablauf_auswahl(&a);
    return true;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 2) { fprintf(stderr, "Aufruf: test_steuer <hier>\n"); return 2; }
    A0 = arena_neu(); W = VERB(A0, argv[1], "/w");
    printf("== Steuerzeichen im Namen beim Löschen (#2308)\n");

    pruefe(da("/user/data/SandroStoreGames/ImageCache/covers/b\001c.jpg"), "Vorher: Datei mit Steuerzeichen liegt in covers");
    /* je Fall ein eigener Prozess: der Kern hält Suchstände in statischen Tabellen - eine zweite Suche im selben Prozess ist nicht vorgesehen */
    int nur = argc >= 3 ? atoi(argv[2]) : -1;   /* Fehlersuche: nur dieser Fall, ohne eigenen Prozess (für gdb) */
    for (int fall = 0; fall < 16; fall++) {
        if (nur >= 0 && fall != nur) continue;
        fflush(stdout);
        pid_t pid = nur >= 0 ? 0 : fork();
        if (pid == 0) {
            fehler = 0;
            if (fall == 0 && loeschen("/user/data/SandroStoreGames")) {
                pruefe(!da("/user/data/SandroStoreGames"), "Sandro-Fall: App-Ordner unter /user/data mit einer Datei mit Steuerzeichen - ganz gelöscht");
                pruefe(!prot_hat("SICHERHEITSSTOPP"), "Sandro-Fall: kein Sicherheitsstopp");
            }
            if (fall == 1 && loeschen("/user/data/OrdnerApp")) {
                pruefe(da("/user/data/OrdnerApp/d\001ir/y.txt"), "Ordner mit Steuerzeichen: bleibt samt Inhalt (wie bisher)");
                pruefe(prot_hat("SICHERHEITSSTOPP") && prot_hat("unsichtbarem Steuerzeichen"), "Ordner mit Steuerzeichen: Sicherheitsstopp mit Grund im Protokoll");
            }
            if (fall == 2 && loeschen("/user/data/AbbildApp")) {
                pruefe(da("/user/data/AbbildApp/s\001.ffpkg"), "Spiel-Abbild mit Steuerzeichen: bleibt (wie bisher)");
                pruefe(prot_hat("unsichtbarem Steuerzeichen"), "Spiel-Abbild mit Steuerzeichen: Grund im Protokoll");
            }
            if (fall == 3 && loeschen("/user/data/LinkApp"))
                pruefe(da("/user/data/LinkApp/l\001nk"), "Verknüpfung mit Steuerzeichen: bleibt (wie bisher)");
            if (fall == 4 && loeschen("/mnt/usb0/UsbApp"))
            {   pruefe(da("/mnt/usb0/UsbApp/b\001c.jpg"), "USB-Laufwerk: Datei mit Steuerzeichen bleibt (nur /user/data ist gelockert)");
                pruefe(prot_hat("unsichtbarem Steuerzeichen"), "USB-Laufwerk: Grund im Protokoll (Prüfung 697)"); }
            if (fall == 5 && loeschen("/user/data/MixApp"))   /* Prüfung 697: Datei UND Ordner mit Steuerzeichen im selben Ordner */
                pruefe(da("/user/data/MixApp/b\001c.jpg") && da("/user/data/MixApp/d\001ir"), "Datei und Ordner mit Steuerzeichen zusammen: alles bleibt");
            if (fall == 6 && loeschen("/user/data/GrossApp"))   /* Prüfung 697: Abbild-Endung in Großbuchstaben */
                pruefe(da("/user/data/GrossApp/s\001.FFPKG"), "Spiel-Abbild .FFPKG (groß) mit Steuerzeichen: bleibt");
            /* NEU 2.0 (#3005, da_Chris86 27.12.2026): ein Unterordner, den die PS5 nicht lesen kann, hält den Rest nicht auf */
            #define ELFLDR "/pldmgr/payloads/local/ps5upload-elfldr"
            if (fall == 7 && loeschen("/user/data/pldmgr-dead1")) {
                pruefe(!da("/user/data/pldmgr-dead1/pldmgr/settings.json") && !da("/user/data/pldmgr-dead1/pldmgr/payloads/repo"), "#3005 unlesbarer Unterordner mit Inhalt: alles andere ist gelöscht");
                pruefe(da("/user/data/pldmgr-dead1" ELFLDR "/drin.txt"), "#3005 der unlesbare Unterordner und sein Inhalt bleiben unangetastet");
                pruefe(!prot_hat("SICHERHEITSSTOPP") && !prot_hat("FEHLER"), "#3005 kein Sicherheitsstopp, kein Fehler im Protokoll");
                pruefe(prot_hat("TEILWEISE entfernt") && prot_hat("übrig: /user/data/pldmgr-dead1" ELFLDR) && prot_hat("selbst nicht lesen"), "#3005 Protokoll: teilweise, was übrig ist und warum");
            }
            if (fall == 8 && loeschen("/user/data/pldmgr-dead1")) {   /* zweiter Versuch: nur noch er ist da */
                pruefe(da("/user/data/pldmgr-dead1" ELFLDR "/drin.txt") && prot_hat("unverändert") && prot_hat("alles andere ist schon weg") && !prot_hat("SICHERHEITSSTOPP") && !prot_hat("FEHLER"),
                       "#3005 zweiter Versuch: unverändert, mit Grund - kein Sicherheitsstopp");
            }
            if (fall == 9 && loeschen("/user/data/pldmgr-dead2"))
                pruefe(!da("/user/data/pldmgr-dead2") && !prot_hat("TEILWEISE") && !prot_hat("SICHERHEITSSTOPP"), "#3005 unlesbarer, aber leerer Unterordner: der ganze Ordner ist weg");
            if (fall == 10) {
                if (loeschen("/user/data/pldmgr-dead3")) pruefe(da("/user/data/pldmgr-dead3/drin.txt") && !prot_hat("SICHERHEITSSTOPP") && prot_hat("was darin liegt, ist unbekannt") && prot_hat("FEHLER") && !prot_hat("schon weg"),
                                                                "#3005 der gewählte Ordner selbst ist unlesbar: bleibt, als Fehler mit Grund");
            }
            if (fall == 11) {   /* Prüfung 756 (P1): beim Prüfen unlesbar, danach doch lesbar - der nie geprüfte Inhalt bleibt */
                setenv("UNLESBAR_EINMAL", "1", 1);
                if (loeschen("/user/data/pldmgr-dead5"))
                    pruefe(da("/user/data/pldmgr-dead5" ELFLDR "/drin.txt") && !da("/user/data/pldmgr-dead5/a.txt") && prot_hat("TEILWEISE entfernt"), "756-1 beim Prüfen unlesbar, beim Löschen lesbar: Inhalt bleibt, der Rest ist weg");
            }
            if (fall == 12 && loeschen("/mnt/usb0/UsbTot"))
                pruefe(da("/mnt/usb0/UsbTot/innen/drin.txt") && !da("/mnt/usb0/UsbTot/gut") && !da("/mnt/usb0/UsbTot/y.txt") && prot_hat("Name ausgeblendet") && !prot_hat("UsbTot/innen –"),
                       "756-7 USB-Laufwerk: Rest weg, der unlesbare Ordner bleibt, sein Name nicht im Protokoll");
            /* NEU 2.1 (F-128, #4089): eine Datei, deren Löschen die PS5 ablehnt, hält den Rest nicht auf */
            if (fall == 13 && loeschen("/user/data/StarrApp")) {
                pruefe(da("/user/data/StarrApp/notices/LICENSE") && !da("/user/data/StarrApp/notices/zz.txt") && !da("/user/data/StarrApp/a.bin") && !da("/user/data/StarrApp/sub"),
                       "F-128 eine nicht löschbare Datei: alles andere ist weg");
                pruefe(!prot_hat("SICHERHEITSSTOPP") && prot_hat("TEILWEISE entfernt") && prot_hat("übrig: /user/data/StarrApp/notices/LICENSE") && prot_hat("die PS5 lehnt das Löschen ab (Invalid argument)"),
                       "F-128 Protokoll: kein Sicherheitsstopp, teilweise, welche Datei und warum");
            }
            if (fall == 14 && loeschen("/user/data/StarrApp"))
                pruefe(da("/user/data/StarrApp/notices/LICENSE") && prot_hat("unverändert") && prot_hat("lehnt das Löschen davon ab; alles andere ist schon weg") && !prot_hat("SICHERHEITSSTOPP") && !prot_hat("FEHLER"),
                       "F-128 zweiter Versuch: unverändert, mit Grund");
            if (fall == 15 && loeschen("/mnt/usb0/UsbStarr"))
                pruefe(da("/mnt/usb0/UsbStarr/notices/MIT") && !da("/mnt/usb0/UsbStarr/a.bin") && !da("/mnt/usb0/UsbStarr/zz.bin") && prot_hat("eine Datei auf dem USB-Laufwerk (Name ausgeblendet) und 1 weitere") && !prot_hat("UsbStarr/notices"),
                       "F-128 USB-Laufwerk: Rest weg, zwei Dateien bleiben, ihre Namen nicht im Protokoll");
            fflush(stdout);
            if (nur >= 0) { printf("FEHLERZAHL %d\n", fehler); return 0; }
            _exit(fehler > 100 ? 100 : fehler);
        }
        int st = 0;
        if (pid < 0 || waitpid(pid, &st, 0) < 0) { printf("FAIL Fall %d: kein Prozess\n", fall); fehler++; continue; }
        if (WIFEXITED(st)) fehler += WEXITSTATUS(st); else { printf("FAIL Fall %d: Absturz (Signal %d)\n", fall, WTERMSIG(st)); fehler++; }
    }
    printf("FEHLERZAHL %d\n", fehler);
    return 0;
}
