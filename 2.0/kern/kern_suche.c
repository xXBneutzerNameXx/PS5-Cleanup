/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_suche.c - die Suche, 1:1 aus Suche.cs (1.0.5):
 * Namen lesen (param.json/param.sfo, Galerie, Trophäen), Einträge merken,
 * ShadowMount-Quellen, M.2 aufklappen, SucheFunde.
 * Muster und Texte sind wörtlich übernommen; jede Funktion trägt den Namen
 * der C#-Methode.
 */
#include "kern.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>   /* NEU 1.8: strncasecmp */
#include <stdint.h>
#include <ctype.h>
#include <time.h>   /* NEU 1.5 (#812): clock_gettime */

#define A (k->a)
static void usb_app_teile(kern *k);   /* NEU 1.4 - siehe unten */
static sliste L1(arena *a, const char *x) { sliste l = {0}; sl_add(a, &l, x); return l; }
static bool sl_enthaelt(const sliste *l, const char *s) { for (int i = 0; i < l->n; i++) if (strcmp(l->e[i], s) == 0) return true; return false; }  /* List.Contains (ordinal) */
static const char *zahl(arena *a, long long n) { return a_fmt(a, "%lld", n); }

/* NEU 1.0.7: Anzeige-Reihenfolge - Apps direkt nach Spielen, Jailbreak zuletzt */
static const int ALLE_KAT_107[KAT_ANZ] = { 1, 6, 2, 3, 4, 5, 7 };
const int *kern_alle_kat(void) { return ALLE_KAT_107; }

/* NEU 1.0.6 (da_Chris86 28.10.2026): Speicherorte - steht vorne am Eintrag, die Bereiche sind danach sortiert */
int kern_pfad_ort(const char *p)
{
    if (!p) return ORT_INTERN;
    if (!strncmp(p, M2 "/", strlen(M2) + 1) || !strcmp(p, M2)) return ORT_M2;
    if (!strncmp(p, USB_ERW "/", strlen(USB_ERW) + 1) || !strcmp(p, USB_ERW)) return ORT_ERW;
    if (!strncmp(p, "/mnt/usb", 8)) return ORT_USB_LAUFWERK;
    return ORT_INTERN;
}
const char *kern_ort_vorsatz(int ort)
{
    /* da_Chris86 03.11.2026 06:28: erweiterter Speicher (USB-Festplatte für Spiele) und USB-Stick (Dateien) klar trennen */
    switch (ort) { case ORT_M2: return "M.2 – "; case ORT_ERW: return T("Erweiterter Speicher – ", "Extended storage – ");
                   case ORT_USB_LAUFWERK: return (T("USB-Laufwerk – ", "USB drive – ")); }   /* da_Chris86 03.11.2026 16:15: auch Festplatten */
    return "";
}
const char *kern_ort_name(int ort)
{
    switch (ort) { case ORT_M2: return T("M.2-SSD", "M.2 SSD");
                   case ORT_ERW: return (T("erweiterter Speicher (USB-Festplatte)", "extended storage (USB drive)"));
                   case ORT_USB_LAUFWERK: return (T("USB-Laufwerk", "USB drive")); }
    return T("interne SSD", "internal SSD");
}

const char *kern_kat_name(int k)
{
    switch (k) {
    case 1: return T("Spiele", "Games");
    case 2: return T("Spielstände", "Saved data");
    case 3: return T("Trophäen", "Trophies");
    case 4: return T("Bilder & Videos", "Photos & videos");
    case 5: return T("Sonstiges", "Other");
    case 6: return T("Apps", "Apps");
    case 7: return T("Jailbreak", "Jailbreak");
    }
    return "";
}
const char *kern_kat_info(int k)
{
    switch (k) {
    case 1: return T("Spiele samt Update und Zusatzinhalten – intern, auf der M.2 und auf dem erweiterten Speicher (USB-Festplatte). Der Ort steht vorne.", "Games with their update and add-ons – internal, on the M.2 and on the extended storage (USB drive). The location comes first.");
    case 2: return T("Spielstände auf der Konsole. Ohne eigene Sicherung endgültig weg.", "Saved data on the console. Without your own backup it is gone for good.");
    case 3: return T("Trophäen-Fortschritt und Trophäen-Listen. Nie mit dem PSN abgeglichene Trophäen sind endgültig weg.", "Trophy progress and trophy lists. Trophies never synced with PSN are gone for good.");
    case 4: return T("Screenshots und Videoclips, je Spiel mit Anzahl.", "Screenshots and video clips, per game with count.");
    case 5: return T("Was keinem Spiel und keiner App mehr gehört oder wo nicht sicher ist, wem es gehört: Updates und Zusatzinhalte ohne Spiel, Reste gelöschter Spiele, Fehlerberichte, temporäre Dateien, unbekannte Ordner.", "Whatever no longer belongs to a game or app, or where it is not certain who it belongs to: updates and add-ons without a game, leftovers of deleted games, error reports, temporary files, unknown folders.");
    case 6: return T("Normale Apps und Homebrew-Tools – Kachel und Daten zusammen, dazu ELF-Dateien aller Speicher.", "Regular apps and homebrew tools – tile and data together, plus ELF files on all storage.");
    case 7: return T("Nur, was dein Jailbreak zum Starten braucht. Nur einzeln wählbar, nie bei der vollständigen Bereinigung.", "Only what your jailbreak needs to start. Single selection only, never part of the full cleanup.");
    }
    return "";
}

/* 2.0 (26.12.2026): der Rest der Suche liegt in kern/suche/ - gleiche Reihenfolge wie vorher, Code unverändert. */
#include "suche/namen.c"   /* Namen */
#include "suche/metadaten.c"   /* Zuordnung und Namen nur aus Metadaten */
#include "suche/merken.c"   /* Einträge merken */
#include "suche/sm_orte_pkg.c"   /* ShadowMount-Orte, Spieldateien, PKG-Felder, ELF-Katalog */
#include "suche/pkg_dateisysteme.c"   /* PKG sammeln, exFAT/UFS/PFS lesen */
#include "suche/ablagen.c"   /* Store, Ausgliedern, Playden, Kraken */
#include "suche/rezepte_tools.c"   /* Die Suche: Abbruch, Rezepte, bekannte Tools */
#include "suche/belege.c"   /* bekannte Apps, Kopf-Namen, Belege */
#include "suche/kennung_bilder.c"   /* Spur, Kennungen, Schluss, Bilder, Kürzel */
#include "suche/reste_payloads.c"   /* Ordner ohne Kachel, Reste, Payloads, Repos, Kopien */
#include "suche/lesen_parallel.c"   /* NEU 2.0 (28.12.2026): Programmdateien mehrerer Laufwerke gleichzeitig lesen */
#include "suche/nachtrag.c"   /* Rezept-Payloads, Bereiche, Namen nachtragen */
#include "suche/lauf.c"   /* Hauptlauf der Suche */
