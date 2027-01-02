/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * sitzung.h - 1:1 nach der Klasse Sitzung in Sitzung.cs (1.0.5):
 * Liste (mit "streng"), Namen, Existiert, Text, Bytes, Schreiben, Befehl,
 * Gesund - aufgebaut auf der Zugriffsschicht statt auf FTP.
 */
#ifndef KERN_SITZUNG_H
#define KERN_SITZUNG_H

#include "zugriff.h"

/* class Datei */
typedef struct { const char *name; bool ist_ordner, ist_link; long long gr_; } datei;   /* gr_ nie direkt lesen: S_GR */
/* List<Datei> - als Zeiger: NULL entspricht null in C# */
typedef struct { datei *e; int n; } dliste;
/* NEU 2.1 (G1): Größe einer Datei aus einer Ordnerliste. In großen USB-Ordnern steht sie beim Nachschauen noch nicht in der Liste (zugriff_groessen_spaeter) -
 * dann wird sie hier nachgesehen und gemerkt. pfad = voller Weg der Datei (wird nur dann gebraucht). -1 = nicht feststellbar */
struct sitzung;
long long s_groesse_holen(struct sitzung *s, const char *pfad, datei *e);
#define S_GR(s, pfad, d_) ((d_)->gr_ != GROESSE_OFFEN ? (d_)->gr_ : s_groesse_holen((s), (pfad), (datei *)(d_)))
#define S_GR0(s, pfad, d_) s_nie_unter_null(S_GR(s, pfad, d_))
static inline long long s_nie_unter_null(long long g) { return g < 0 ? 0 : g; }

typedef struct sitzung {
    zugriff *z;
    arena *a;                            /* hier landen alle Ergebnisse */
    bool (*abbruch)(void *ctx);          /* Abbruch durch den Nutzer: vor jeder Ordnerliste geprüft */
    void *abbruch_ctx;
    const char *letzter_fehler;          /* Ftp.LetzterFehler */
    int ausgelassen;                     /* NEU 1.1 (Codex-Prüfung 324): Namen, die zerlege() ausließ (Steuerzeichen) - Zähler über die Sitzung */
    int ausgelassen_datei;               /* NEU 1.9 (#2308): davon gewöhnliche Dateien (kein Ordner, keine Verknüpfung, kein Spiel-Abbild) */
    /* NEU 1.2 (Leistung): während einer Suche gelesene Ordnerlisten (s_liste) - nur solange merken gesetzt ist (kern_suche_funde) */
    bool merken;
    struct liste_merk *merk; int merk_n, merk_cap;
} sitzung;
void s_merken(sitzung *s, bool an);   /* NEU 1.2: an = ab jetzt merken (leer), aus = vergessen */

sitzung    *sitzung_neu(zugriff *z, arena *a);
void        sitzung_ablehnung_merken(const char *befehl, const char *pfad, antwort a);   /* NEU 2.1: jeder abgelehnte Schritt (Löschen, Sichern, Zurückholen) */
int         sitzung_lesefehler_gleich(void);          /* NEU 2.1: so oft kam eine schon gemerkte Zeile noch einmal */
void        sitzung_lesefehler_leeren(void);          /* NEU 1.9 (Prüfung 732 C1.1): was beim Lesen nicht ging (ohne "550 no") */
int         sitzung_lesefehler_gesamt(void);
int         sitzung_lesefehler_zahl(void);            /* höchstens 40 gemerkte Zeilen */
const char *sitzung_lesefehler_zeile(int i);
antwort     s_befehl(sitzung *s, const char *befehl, const char *pfad);   /* pfad darf NULL sein */
dliste     *s_liste(sitzung *s, const char *pfad, bool streng);
sliste      s_namen(sitzung *s, const char *pfad, bool streng);
bool        s_existiert(sitzung *s, const char *pfad);
bool        s_kopf(sitzung *s, const char *pfad, size_t n, const unsigned char **d, size_t *len);   /* NEU 1.1: Dateianfang */
bool        s_lies_ab(sitzung *s, const char *pfad, long long ab, size_t n, unsigned char *ziel, size_t *len);   /* NEU 1.0.8: n Bytes ab Stelle ab */
int         s_enthaelt(sitzung *s, const char *pfad, const void *m, size_t ml);
void        s_stuecke_vorab(sitzung *s, const char *pfad);                    /* NEU 2.0 (28.12.2026): gleichzeitiges Lesen, siehe sitzung.c */
int         s_stuecke_ergebnis(sitzung *s, const char *pfad, antwort a);
bool        s_speicher_halt(void);
void        s_speicher_pruefen(const char *pfad);
int         s_stuecke(sitzung *s, const char *pfad, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c);   /* NEU 1.0.7: stückweise, 1 gelesen, -1 nicht lesbar */   /* NEU 1.0.6 Fix: 1 ja, 0 nein, -1 nicht lesbar */
const char *s_text(sitzung *s, const char *pfad);
bool        s_bytes(sitzung *s, const char *pfad, const unsigned char **d, size_t *n);  /* false = null */
bool        s_schreiben(sitzung *s, const char *pfad, const void *d, size_t n);
bool        s_gesund(sitzung *s);

/* Text eines Fehlers wie in 1.0.5 */
const char *s_verweigert_text(sitzung *s, const char *pfad, antwort a);

#endif
