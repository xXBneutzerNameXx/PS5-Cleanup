/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * app.c - Bedienung mit dem DualSense, so einfach wie 1.0.5:
 *   Starten -> Konsole/Speicher prüfen -> Bereinigung auswählen -> Ergebnis kontrollieren -> Bestätigen.
 * Alle Abläufe, Fragen und Texte kommen unverändert aus kern/ablauf.c (= Fenster.cs von 1.0.5).
 * Diese Datei zeichnet nur und gibt die Antworten des Nutzers zurück.
 *
 * Fassungen (app/bauen.sh): schritt9/pruefen/simulation löschen NICHTS (ohne KERN_LOESCHEN, Zugriff = Simulation).
 * Nur die Fassung "release" (mit KERN_LOESCHEN) löscht wirklich - erst nach ausdrücklicher Bestätigung.
 *
 * Fäden: Der Hauptfaden zeichnet und liest den Controller. Suchen/Löschen läuft im Arbeits-Faden
 * (wie Starte() in 1.0.5); Fragen aus dem Arbeits-Faden warten, bis der Nutzer geantwortet hat.
 */
#include <SDL2/SDL.h>
#include <pthread.h>
#include <sched.h>     /* NEU 1.4: sched_yield (Zeichnen auf mehreren Kernen, stil_11.h) */
#include <errno.h>
#include <stdint.h>
#include <limits.h>   /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): LONG_MAX (datei_stueck) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>   /* NEU 1.1: strcasecmp (Update holen) */
#include <sys/stat.h>
#include <time.h>
#include <math.h>     /* NEU 1.0.8 (Arbeitsplan 4.1): geglättete Ecken, Kreise und Linien */
#ifdef KERN_LOESCHEN
#include <fcntl.h>    /* NEU 02.11.2026 (Prüfung p8, Befund 3): Protokolldatei mit O_NOFOLLOW öffnen */
int fsync(int);       /* NEU 1.6 (Codex 611): aus unistd.h - fsync für das Protokoll (prot_noch_gut) */
ssize_t read(int, void *, size_t);   /* NEU 1.6: aus unistd.h (geht hier wegen dup() nicht) - upd_neu_starten liest die abgelegte ELF */
int close(int);
int close(int);       /* aus unistd.h - das ganze unistd.h nicht, weil app.c eine eigene Funktion dup() hat */
#endif
#include "../kern/ablauf.h"
#include "plattform.h"
#include "upd_suche.h"          /* NEU 1.3: alte Programmdatei für "Update holen - Ja, ersetzen" auch ohne Nachschauen finden */
#include "version_vgl.h"        /* NEU 1.5 (Arbeitsplan Punkt 7): die neueste Version gewinnt */
#include "qrcodegen.h"        /* NEU 1.0.7 (03.11.2026): QR-Code für die freiwillige Rückmeldung (Project Nayuki, MIT) */
#include "fern.h"             /* NEU 1.0.9: Bedienung im Browser (doku/PLAN_1.0.9.md) */
#include "cJSON.h"            /* NEU 1.0.9: Zustand und Liste für den Browser als JSON */
#ifdef GPU   /* NEU 2.0 (da_Chris86 23.12.2026): Grundbausteine auf dem Grafikchip - app/gpu_zeichnen.c, doku/ARBEITSPLAN_2.0.md */
#include "gpu_zeichnen.h"
static inline void SDL_FreeSurface_echt(SDL_Surface *s) { SDL_FreeSurface(s); }
static inline void gz_surf_frei(SDL_Surface *s) { gz_bild_vergessen(s); SDL_FreeSurface(s); }   /* Bild weg -> Textur weg */
#define SDL_FreeSurface(s) gz_surf_frei(s)
#endif
#include <dirent.h>           /* NEU 1.0.8 (PS5-Test 07.11.2026): Bilder der Spielstände (spielstand_bild) - in jeder Fassung */

#define STB_TRUETYPE_IMPLEMENTATION
#include "../probelauf/fremd/stb_truetype.h"
#ifdef PS5_APP
/* NEU 1.4 (da_Chris86 23.11.2026 15:32: "in der App fehlt der Hintergrund"; Protokoll: "Hintergrund fehlt, Glas fehlt"): in der App mit
 * eigener Kachel reicht der normale Speicher (malloc) nicht für große Blöcke - schon 8 MB für das Hintergrundbild schlugen fehl. Große
 * Blöcke (ab 512 KB) holt sich die App deshalb direkt vom System (mmap), kleine wie bisher. Vor jedem Block steht, woher er kam und wie
 * groß er ist - so gibt gross_frei ihn richtig zurück. Genutzt für Bilder (stb_image), Milchglas und Bildflächen. */
#include "gross.h"
#define STBI_MALLOC(n) gross_holen(n)
#define STBI_REALLOC(p, n) gross_neu(p, n)
#define STBI_FREE(p) gross_frei(p)
#define GROSS_MALLOC(n) gross_holen(n)
#else
#define GROSS_MALLOC(n) malloc(n)
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG   /* NEU 1.0.9 (da_Chris86 08.11.2026 22:49): Kachelbild des Payload Managers ist ein JPEG namens icon0.png - die PS5 zeigt es, wir bisher nicht */
#define STBI_NO_STDIO
#include "../probelauf/fremd/stb_image.h"
#include "../kern/jxr_lesen.h"
#ifdef MITSCHNITT
#if !defined(KERN_LOESCHEN)
#error "MITSCHNITT nur in der Test-Fassung der echten Version (mit KERN_LOESCHEN)"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO                  /* geschrieben wird nur über eigene Dateien (O_EXCL, O_NOFOLLOW) */
#include "../probelauf/fremd/stb_image_write.h"   /* Sean Barrett, gemeinfrei bzw. MIT - nur für die Bildschirmbilder der Test-Fassung */
#include "../db/db_lesen.h"
#include <sys/types.h>
ssize_t write(int, const void *, size_t);   /* aus unistd.h - das ganze unistd.h nicht (eigene Funktion dup(), siehe oben) */
#endif

#define EINBINDEN(name, datei)                                              \
  __asm__(".section .rodata\n.global " #name "\n.balign 16\n" #name ":\n"   \
          ".incbin \"" datei "\"\n.global " #name "_ende\n" #name "_ende:\n" \
          ".byte 0\n.previous\n");                                          \
  extern const unsigned char name[], name##_ende[];
EINBINDEN(schrift_normal, "../probelauf/fremd/DejaVuSans.ttf")
EINBINDEN(schrift_fett, "../probelauf/fremd/DejaVuSans-Bold.ttf")
/* NEU 1.1 (Entwurf 15.11.2026): Schrift Inter (OFL-1.1, Teilmenge lateinisch, app/bilder_11) - Zeichen, die Inter nicht hat (✕ ○ △ □,
 * fremde Schriften in Spielnamen), kommen weiter aus DejaVu */
EINBINDEN(schrift_inter, "bilder_11/Inter-Medium.ttf")   /* PS5-Test 08.12.2026 (da_Chris86: "ein bisschen dicker, aber allgemein"): Grundschrift Medium statt Regular (Inter 4.1, ganze Schrift) */
EINBINDEN(schrift_inter_fett, "bilder_11/Inter-Bold.otf")
EINBINDEN(schrift_inter_halb, "bilder_11/Inter-SemiBold.otf")
EINBINDEN(schrift_inter_extra, "bilder_11/Inter-ExtraBold.otf")
EINBINDEN(logo_png, "../probelauf/logo.png")
EINBINDEN(start_jpg, "bilder_11/start_bild.jpg")   /* NEU 1.4 (da_Chris86 24.11.2026): Startbild der App */

#define BREITE 1920
#define HOEHE 1080
/* 30.12.2026: Einzahl auch in der Zeile über den Kacheln ("1 Bereiche", "1 titles") */
#define BEREICHE_N(n) ((n) == 1 ? T("1 Bereich", "1 area") : a_fmt(fa, T("%d Bereiche", "%d areas"), n))
#define TITEL_N(n) ((n) == 1 ? T("1 Titel", "1 title") : a_fmt(fa, T("%d Titel", "%d titles"), n))
#define TITEL_INST(n, inst) ((n) == 1 && (inst) == 1 ? T("1 Titel · installiert", "1 title · installed") : (n) == 1 ? T("1 Titel", "1 title") : a_fmt(fa, T("%d Titel · %d installiert", "%d titles · %d installed"), n, inst))
#define EINTRAEGE(n) ((n) == 1 ? T(" Eintrag", " entry") : T(" Einträge", " entries"))   /* NEU 1.1 (U11): Einzahl */
#define VERSION_HAUPT "2.0"   /* NEU 1.7 (Punkt 1): die EINZIGE Stelle mit der Versionsnummer - Anzeige, Update-Vergleich und alle Bau-/Testskripte lesen sie (vorher stand sie an acht Stellen) */
#ifdef PRUEFLAUF
#include "pruefen.h"
#define VERSION_TEXT VERSION_HAUPT " Prüflauf (nur lesen)"
#elif defined(NUR_LESEN)
#define VERSION_TEXT VERSION_HAUPT " Test (nur lesen)"   /* PS5-Test 19.11.2026: stand noch auf 1.0.6 */
#else
#ifdef KERN_LOESCHEN
#if defined(MITSCHNITT) && defined(BILDER_FASSUNG)   /* NEU 1.1 (da_Chris86 16.11.2026 18:37): Bilder-Fassung - Anzeige wie die Veröffentlichung */
#define VERSION_TEXT VERSION_HAUPT
#define FENSTER_TITEL "PS5 Cleanup 1.1 Bilder-Fassung · Bau " __DATE__ " " __TIME__   /* nicht sichtbar (Vollbild) - Build-Kennung für die Stick-Prüfung */
#elif defined(MITSCHNITT)   /* NEU 1.0.8 (Arbeitsplan 2.7): Test-Fassung für den Abschlusstest - Bauzeit sichtbar, damit klar ist, welche läuft */
#define VERSION_TEXT VERSION_HAUPT " TESTLAUF · Bau " __DATE__ " " __TIME__
#define VERSION_TEXT_EN VERSION_HAUPT " TEST RUN · Build " __DATE__ " " __TIME__
#define VERSION_BAU "Bau " __DATE__ " " __TIME__          /* NEU 1.1 (da_Chris86 15.11.2026 23:24): Bauzeit auch neben dem Update-Hinweis sichtbar */
#define VERSION_BAU_EN "Build " __DATE__ " " __TIME__
#else
#define VERSION_TEXT VERSION_HAUPT                /* 02.11.2026 (da_Chris86, finaler Plan 1.0.7 Punkt 7): ohne "Vorschau"; 06.11.2026: 1.0.8 (Arbeitsplan Phase 5); 08.11.2026: 1.0.9; 14.11.2026: 1.1 (da_Chris86: "Die nächste Version heißt 1.1") */
#endif
#else
#define VERSION_TEXT VERSION_HAUPT " TEST · Bau " __DATE__ " " __TIME__   /* Testfassung - ohne Löschbefehle gebaut, löscht nie; 31.10.2026: Bauzeit sichtbar (welche Fassung läuft?) */
#define VERSION_TEXT_EN VERSION_HAUPT " TEST · Build " __DATE__ " " __TIME__   /* NEU 1.0.8: englische Oberfläche "Build" statt "Bau" */
#define VERSION_BAU "Bau " __DATE__ " " __TIME__
#define VERSION_BAU_EN "Build " __DATE__ " " __TIME__
#endif
#endif
#ifndef VERSION_TEXT_EN
#define VERSION_TEXT_EN VERSION_TEXT
#endif
#ifndef FENSTER_TITEL
#define FENSTER_TITEL "PS5 Cleanup " VERSION_TEXT
#endif
#define VERSION_ANZEIGE (SP_EN ? VERSION_TEXT_EN : VERSION_TEXT)   /* NEU 1.0.8: Kopf, Protokoll-Datei und Absturzmeldung in der eingestellten Sprache */
/* NEU 1.3 (Codex-Prüfung 372, P1): welche Art von Fassung - die TV-App bedient nur einen Hintergrund derselben Art (eine Test-TV-App
 * zeigt "nur lesen" und dürfte nie einen löschenden Hintergrund bedienen) */
#if defined(KERN_LOESCHEN)
#define FASSUNG_ART "echt"
#elif defined(NUR_LESEN)
#define FASSUNG_ART "nur_lesen"
#else
#define FASSUNG_ART "simulation"
#endif
/* E-3012-02 (da_Chris86 30.12.2026 10:41/10:48, Anlass #3494 "PS5 Cleanup 1.9.2"): PS5 Cleanup ist frei, jeder darf es selbst bauen und ändern. Damit ein
 * Eigenbau nicht für eine Fassung von da_Chris86 gehalten wird, steht dort "Eigenbau" - und er schickt keine Rückmeldungen an dessen Seite.
 * siegel.h (SIEGEL_VERSION) liegt nur bei da_Chris86, nicht im öffentlichen Quellcode. Bitte so lassen: geänderte Fassungen müssen als geändert
 * erkennbar sein (LIZENZ_ZUSATZ.txt, GPL-3.0 Abschnitt 5 a und 7). */
#if defined(__has_include)
#if __has_include("siegel.h")
#include "siegel.h"
#endif
#endif
#ifndef SIEGEL_VERSION
#define SIEGEL_VERSION ""
#endif
static bool eigenbau(void)
{
#ifdef VORSCHAU
    static int e = -1; if (e < 0) e = getenv("VORSCHAU_EIGENBAU") != NULL; if (e) return true;   /* Test */
#endif
    return strcmp(SIEGEL_VERSION, VERSION_HAUPT) != 0;
}
#define EIGENBAU_TEXT T("Eigenbau – nicht von da_Chris86", "Custom build – not by da_Chris86")
#ifdef VERSION_TEST   /* NEU 1.1: nur für die Update-Test-ELF (bauen.sh mit VERSION_TEST=..., nur testlauf) - gibt sich als ältere Version aus */
#define VERSION_NUMMER VERSION_TEST
#else
#define VERSION_NUMMER VERSION_HAUPT  /* NEU 1.0.9: nur die Nummer - damit vergleicht der Update-Hinweis (in allen Fassungen gleich) */
#endif
/* NEU 1.5 (Arbeitsplan Punkt 7): Versionsmarke in der Programmdatei - so erkennt jede Kopie von PS5 Cleanup, welche Datei neuer ist */
/* NEU 1.9 (Prüfung 675 P1): retain - sonst wirft --gc-sections die Marken weg (im Code nie gelesen; app_elf_version & Co. lesen sie
 * aus der Datei) */
__attribute__((used, retain)) static const char VERSION_MARKE[] = VERSION_MARKE_KOPF VERSION_NUMMER "\n";
__attribute__((used, retain)) static const char BAU_MARKE[] = "PS5CLEANUP-BAU " __DATE__ " " __TIME__ "\n";   /* NEU 1.5: bauen_release.sh liest sie aus dem Hintergrund (HG_BAU) */

/* Farben wie 1.0.5 (Fenster.xaml) */
#define F_HG        0x141519
#define F_KARTE     0x1F2127
#define F_KARTE2    0x26282F
#define F_RAND      0x3A3E49
#define F_TEXT      0xE8E8EA
#define F_GRAU      0x9CA1AD
#define F_BLAU      0x2F6FDB
#define F_BLAU_HELL 0x7FB2FF
#define F_GRUEN     0x5CD08A
#define F_GRUEN_HG  0x173525
#define F_MINT      0x8FE0B5
#define F_GELB      0xF2C46B
#define F_GELB_HG   0x3A2E14
#define F_ORANGE    0xFF9F66
#define F_ROT       0x8B2A2A
#define F_ROT_RAND  0xAA3333
#define F_ROT_TEXT  0xFF8A8A
#define F_FOKUS     0x2B3A5C

/* 2.0 (26.12.2026): der Rest der Oberfläche liegt in app/teile/ - gleiche Reihenfolge wie vorher, Code unverändert. */
#include "teile/zeichnen.c"   /* Zeichnen und Grundbausteine der Oberfläche */
#include "teile/zustand.c"   /* gemeinsamer Zustand Arbeits-Faden und Oberfläche */
#include "teile/kern_ablaeufe.c"   /* Kern und Abläufe */
#include "teile/bedienzustand_update.c"   /* Bedienzustand, Bildschirme, Update-Hinweis */
#include "teile/auswahl.c"   /* Auswahl */
#include "teile/kacheln.c"   /* NEU 2.0 (N4): Auswahl als Kacheln je Titel */
#include "teile/bestaetigen.c"   /* Bestätigen und Alles bereinigen */
#include "teile/laeuft.c"   /* Nachschauen läuft, Löschen läuft */
#include "teile/fertig_rueckmeldung.c"   /* Fertig, Nicht alles gelöscht, Rückmeldung */
#include "teile/fragen.c"   /* Fragen und Fehler als eigene Seite */
#include "teile/browser_tasten.c"   /* Bedienung im Browser am Fernseher, Tasten */
#include "teile/update_optionen.c"   /* Update holen, Optionen */
#include "teile/kacheln_tasten.c"   /* NEU 2.0 (N4): Tasten der Kacheln */
#include "teile/sicherung_seite.c"   /* Seite Sichern und Wiederherstellen */
#include "teile/browser_befehle.c"   /* Bedienung im Browser - Daten und Befehle */
#include "teile/vorschau_hauptschleife.c"   /* Vorschau am PC, Hauptschleife */
