/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * hilfen.h - 1:1 nach der Klasse H in Sitzung.cs (1.0.5) plus die direkten
 * Regex-Aufrufe des C#-Kerns. Die Suchmuster werden WÖRTLICH aus 1.0.5
 * übernommen und mit PCRE2 ausgewertet (gleiche Mustersprache wie .NET).
 *
 * Optionen wie in 1.0.5:
 *   H.M / H.Mt / H.R   -> IgnoreCase | CultureInvariant  (hier: CASELESS, UTF, UCP)
 *   H.Like             -> zusätzlich Singleline           (hier: DOTALL)
 *   Regex.* direkt     -> ohne Optionen                   (hier: UTF, UCP)
 * Texte mit ungültigem UTF-8 werden vor dem Vergleich so umgewandelt, wie
 * .NET sie gelesen hätte (ungültige Bytes -> U+FFFD).
 */
#ifndef KERN_HILFEN_H
#define KERN_HILFEN_H

#include "basis.h"

typedef struct {
    bool ok;               /* Match.Success */
    const char *wert;      /* Match.Value  ("" wenn kein Treffer) */
    int ngr;               /* Anzahl Gruppen inkl. Gruppe 0 */
    const char **gr;       /* Groups[i].Value ("" wenn die Gruppe nicht beteiligt ist) */
} htreffer;

/* Klasse H (Sitzung.cs) */
bool        h_m(const char *s, const char *muster);
htreffer    h_mt(arena *a, const char *s, const char *muster);
const char *h_r(arena *a, const char *s, const char *muster, const char *ersatz);
bool        h_like(const char *s, const char *wild);
bool        h_hat(const sliste *l, const char *s);
bool        h_gleich(const char *a, const char *b);
bool        h_steuerzeichen(const char *s);
const char *h_eltern(arena *a, const char *p);     /* wirft wie .NET, wenn kein '/' drin ist */
const char *h_blatt(arena *a, const char *p);

/* Regex.Escape */
const char *h_escape(arena *a, const char *s);

/* direkte Regex-Aufrufe (ohne IgnoreCase) */
bool        r_m(const char *s, const char *muster);                         /* Regex.IsMatch */
int         r_anzahl(const char *s, const char *muster);                    /* Regex.Matches(..).Count */
sliste      r_alle(arena *a, const char *s, const char *muster);            /* Regex.Matches(..) -> Value */
const char *r_r(arena *a, const char *s, const char *muster, const char *ersatz); /* Regex.Replace */
const char *h_text_schwaerzen(arena *a, const char *x);   /* NEU 1.2: Freitext der Rückmeldung ohne Adressen und lange Nummern */
sliste      r_split(arena *a, const char *s, const char *muster);           /* Regex.Split */

/* Text so, wie .NET ihn aus UTF-8 gelesen hätte (ungültig -> U+FFFD) */
const char *h_net_text(arena *a, const char *s);
/* string.Trim() / TrimStart('﻿') */
const char *h_trim(arena *a, const char *s);
const char *h_ohne_bom(const char *s);

/* Fehlertext der letzten Muster-Übersetzung (für die Tests) */

/* NEU 1.0.9 (Update-Hinweis beim Start, da_Chris86 08.11.2026): Versionsnummern wie "1.0.10" oder "v1.0.9" vergleichen. Gültig sind
 * 1 bis 4 Zahlen (je höchstens 5 Ziffern) mit Punkten dazwischen, davor höchstens ein v oder V - alles andere (z. B. "1.0.9-beta") ist
 * ungültig. kern_version_neuer: true nur, wenn beide gültig sind und neu größer ist als alt (fehlende Stellen zählen als 0). */
bool        kern_version_gueltig(const char *v);
bool        kern_version_neuer(const char *neu, const char *alt);

/* E-2912-09 (da_Chris86 29.12.2026 21:42: "die Account-ID oder alles, was auf eine Identität des Nutzers hinweist. Ich möchte davon nichts in den
 * Protokollen"): jede Protokollzeile geht hier durch (app/teile/zustand.c ui_log, plattform_protokoll_zeile). Aus /user/home/<Nummer> und "Konto <Nummer>"
 * wird "Konto 1" (Zählung der Konsole, kern_id_konten; Konten, die es hier nicht gibt: "Konto A"), aus der Kennung der Konsole "PS5-[Kennung]",
 * bekannte Kontonamen und Account-IDs (kern_id_geheim) fallen ganz heraus. Rückgabe: neuer Text (free) oder NULL = nichts zu ändern */
void        kern_id_konten(const char *const *nr, int n);
void        kern_id_geheim(const char *wert, const char *ersatz);
char       *kern_technik_en(const char *t);         /* NEU 2.1: technische Antworten in einer Protokollzeile auf Englisch (technik_en.h); NULL = nichts zu tun */
char       *kern_ohne_identitaet(const char *t);
const char *kern_ohne_identitaet_a(arena *a, const char *t);   /* dasselbe im Speicher a; nichts zu ersetzen: t selbst */
const char *h_protokoll_kuerzen(arena *a, const char *x, size_t max);   /* F-080: Protokoll der Rückmeldung - Anfang bleibt, erst wird die Fundliste kürzer */

#endif
