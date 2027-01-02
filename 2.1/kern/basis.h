/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * basis.h - Speicher, Texte, Listen, Wörterbuch, Ausnahmen.
 * Grundlage, damit der Kern 1:1 wie der C#-Kern von 1.0.5 geschrieben
 * werden kann (Listen, Dictionary mit Einfüge-Reihenfolge, try/catch).
 */
#ifndef KERN_BASIS_H
#define KERN_BASIS_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <setjmp.h>

/* NEU 18.11.2026 (Codex): fester, gemeinsamer Text, damit die Erkennung in kern_loeschen.c nicht am editierten Wortlaut hängt */
#define PS5C_ZIEL_KEIN_ORDNER "Ziel ist kein Ordner"
#define PS5C_UNLESBAR_SELBST "Gewählter Ordner nicht lesbar:"   /* NEU 2.0 (Prüfung 756) */
#define PS5C_DATEI_REST "Datei übrig"   /* NEU 2.1 (F-128, #4089): "<Text> (gelöscht <n>, übrig <m>, Fehler <Grund>): <Pfad der ersten>" */
#define PS5C_UNLESBAR_REST "Unlesbarer Ordner übrig"   /* NEU 2.0 (#3005): alles andere ist gelöscht - "<Text> (gelöscht <n>): <Pfad>" */

/* ---------------------------------------------------------------
 * Arena: aller Speicher einer Suche/Löschung liegt in einer Arena und
 * wird am Ende in einem Stück freigegeben. Dadurch sind Ausnahmen
 * (longjmp) ohne Speicherlecks möglich.
 * --------------------------------------------------------------- */
typedef struct arena arena;
arena *arena_neu(void);
void   arena_frei(arena *a);
/* NEU 2.1 (F-110): Stand merken und dorthin zurück - alles, was danach aus der Arena kam, ist wieder frei (für Schleifen über viele Einträge, deren Zwischentexte niemand
 * mehr braucht). Nur in dem Faden, dem die Arena gerade allein gehört. */
typedef struct { void *block; size_t frei; } arena_stand;
arena_stand arena_merken(arena *a);
void arena_zurueck(arena *a, arena_stand s);
/* NEU 2.1 (F-111, .44 01.01.2027: 203 MB beim Zurückholen von 1.200 Einträgen): Zwischentexte eines Hilfstexts (Name, Zeile, Kennung ...) kommen in einen Abfall-Speicher
 * des Fadens, im Ziel bleibt nur das Ergebnis - vorher blieben je Name rund 1 KB liegen, solange die Seite oder die Suche lebte.
 * const abfall m = abfall_an(); const char *r = <rechnen mit m.a>; return abfall_aus(m, a, r);  Verschachteln geht (Ziel = Abfall eines äußeren Aufrufs: der
 * räumt auf). Eine Ausnahme dazwischen räumt FANGE auf. */
typedef struct { arena *a; arena_stand s; } abfall;
extern _Thread_local int abfall_tiefe;
abfall abfall_an(void);
const char *abfall_aus(abfall m, arena *ziel, const char *ergebnis);   /* NULL bleibt NULL */
void abfall_fang(int tiefe);
/* F-057 (30.12.2026): der Speicher der Oberfläche (fa in app/, a->ta in ablauf.c) gehört allein ihrem Faden - sie gibt ihn mehrmals je Sekunde frei.
 * Holt der Arbeitsfaden etwas daraus, stürzt das Programm irgendwann ab. Die PC-Fassung merkt sich den Faden und bricht sofort ab. */
#ifdef VORSCHAU
arena *arena_oberflaeche(arena *a);
#else
#define arena_oberflaeche(a) (a)
#endif
unsigned long arena_nummer(const arena *a);        /* NEU 2.0: fortlaufend, nie zweimal (die Adresse einer freigegebenen Arena kommt wieder) */
void  *a_hole(arena *a, size_t n);                 /* mit 0 gefüllt */
/* NEU 1.0.6.1 (Absturz auf FW 13.60, 30.10.2026): Speicherverbrauch des Kerns (alle Arenen) und letzter Grund vor abort().
 * basis_kein_speicher: wird aufgerufen, bevor das Programm mangels Arbeitsspeicher abbricht (PS5: Meldung + Protokoll). */
size_t basis_speicher_belegt(void);                 /* Byte, gerade belegt */
size_t basis_speicher_spitze(void);                 /* Byte, Höchststand */
extern void (*basis_kein_speicher)(size_t n);
/* NEU 1.6 (PS5-Test 06.12.2026, App-Absturz "abort is called"): bevor a_hole mangels Speicher abbricht, darf das Programm Zwischenspeicher
 * freigeben (Rückgabe: freigegebene Byte, 0 = nichts) - dann ein zweiter Versuch. */
extern size_t (*basis_speicher_frei)(void);
/* NEU 1.9 (Rückmeldung #2209): reicht der normale Speicher (malloc) für einen Arena-Block nicht, holt a_hole ihn hier (z. B. mmap);
 * basis_block_frei gibt ihn mit seiner Größe zurück. NULL = kein zweiter Weg. */
extern void *(*basis_block_holen)(size_t n);
extern void (*basis_block_frei)(void *p, size_t n);
extern const char *volatile basis_grund;            /* NULL oder Grund für einen Abbruch (abort) */
extern const char *volatile basis_schritt;          /* was die Oberfläche gerade macht (für die Absturzmeldung) */
extern volatile int basis_zaehlt;                   /* 1 = das Größenzählen im Hintergrund läuft */
/* NEU 1.8 (Arbeitsplan Punkt 1: Höchststände bis 312 MB, das Protokoll sagte nicht, wobei): was DIESER Faden gerade macht. Bei jedem neuen
 * Höchststand wird es gemerkt; basis_spitze_wo nennt es (ohne Angabe: ein Faden ohne Angabe, z. B. Anzeige oder Browser-Bedienung).
 * de/en: feste Texte (Literale); was: z. B. Name des Eintrags oder Pfad - wird sofort kopiert. */
void basis_wo_setzen(const char *de, const char *en, const char *was);
/* NEU 2.1 (Frühwarnung, da_Chris86 1.1.2027 10:06): wie viel von einer festen Wartezeit wurde gebraucht? Gemerkt wird je Art der längste Fall; basis_frist_zeile nennt nur, was
 * mehr als die Hälfte brauchte (true = Zeile i gibt es). So zeigt das Protokoll eine zu knappe Zeitgrenze, bevor etwas daran scheitert. was = fester Text (nur der Zeiger bleibt). */
void basis_frist(const char *was, int ms, int grenze);
bool basis_frist_zeile(int i, char *aus, size_t n, bool en);
void basis_spitze_wo(char *aus, size_t n, bool en);   /* "" = noch nichts gemerkt */
/* NEU 1.0.6 Fix: Faden starten wie pthread_create, aber mit mindestens 1 MB Stapel (nie weniger als die Voreinstellung) */
#include <pthread.h>
int basis_faden(pthread_t *t, void *(*f)(void *), void *x);
/* NEU 1.0.6 Fix: Byte-Folge suchen (memmem gibt es in der PS5-Bibliothek nicht) */
const void *basis_suche(const void *d, size_t n, const void *m, size_t ml);
char  *a_kopie(arena *a, const char *s);           /* NULL -> "" */
char  *a_kopie_n(arena *a, const char *s, size_t n);
char  *a_fmt(arena *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
char  *a_verb(arena *a, ...);                      /* Texte aneinander, Ende mit NULL */
#define VERB(a, ...) a_verb((a), __VA_ARGS__, (const char *)NULL)

/* ---------------------------------------------------------------
 * Listen (wie List<string> / List<T>)
 * --------------------------------------------------------------- */
typedef struct { const char **e; int n, cap; } sliste;
void sl_add(arena *a, sliste *l, const char *s);
void sl_add_alle(arena *a, sliste *l, const sliste *von);
sliste sl_kopie(arena *a, const sliste *l);
const char *sl_join(arena *a, const sliste *l, const char *trenner);

typedef struct { void **e; int n, cap; } pliste;
void pl_add(arena *a, pliste *l, void *p);

/* ---------------------------------------------------------------
 * Wörterbuch Text -> Wert mit Einfüge-Reihenfolge (wie Dictionary in .NET
 * ohne Entfernen). ci = Schlüssel ohne Groß/klein (wie H.Tab<T>()).
 * NEU 2.0 (27.12.2026, Bedienung so schnell wie 1.9): ix = Verzeichnis (Streuwert -> Stelle in e) ab MT_IX_AB Einträgen, gepflegt nur von
 * mt_setze; ohne ix wird wie bisher von vorn gesucht. Einträge nur über mt_setze anlegen (Werte v dürfen direkt geändert werden); wer Einträge
 * herausnimmt oder verschiebt (nur zugriff_sim.c), setzt ix = NULL.
 * --------------------------------------------------------------- */
typedef struct { const char *k; void *v; } mpaar;
typedef struct { mpaar *e; int n, cap; bool ci; int *ix; } mtab;   /* ix[0] = Zahl der Fächer - 1 (Zweierpotenz - 1), danach je Fach Stelle + 1 (0 = leer) */
mtab  mt_neu(bool ci);
int   mt_index(const mtab *t, const char *k);      /* -1 = fehlt */
bool  mt_hat(const mtab *t, const char *k);
void *mt_hole(const mtab *t, const char *k);       /* NULL wenn fehlt */
void  mt_setze(arena *a, mtab *t, const char *k, void *v);

/* ---------------------------------------------------------------
 * Ausnahmen (wie throw/catch in C#)
 *
 *   VERSUCHE {
 *       ...                      (kein return/break/goto aus dem Block!)
 *   } FANGE {
 *       if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN();
 *   } ENDE_VERSUCHE;
 *
 * Variablen, die im VERSUCHE-Block geändert und danach benutzt werden,
 * müssen volatile sein.
 * --------------------------------------------------------------- */
typedef enum {
    AUSN_KEINE = 0,
    AUSN_FEHLER,      /* Exception */
    AUSN_IO,          /* IOException */
    AUSN_ABBRUCH,     /* AbbruchAusnahme (Nutzer hat abgebrochen) */
} ausn_t;

typedef struct fangpunkt { jmp_buf j; struct fangpunkt *vor; int ab; } fangpunkt;
extern _Thread_local fangpunkt *ausn_oben;
extern _Thread_local ausn_t ausn_art;
extern _Thread_local char ausn_text[2048];

void wirf(ausn_t art, const char *text) __attribute__((noreturn));
void weiterwerfen(void) __attribute__((noreturn));

#define VERSUCHE { fangpunkt _fp; _fp.vor = ausn_oben; _fp.ab = abfall_tiefe; ausn_oben = &_fp; \
                   if (setjmp(_fp.j) == 0) {
#define FANGE        ausn_oben = _fp.vor; } else { ausn_oben = _fp.vor; abfall_fang(_fp.ab);
#define ENDE_VERSUCHE } }
#define WEITERWERFEN() weiterwerfen()

/* Sprache (wie Sp.EN / Sp.T in Sprache.cs) */
extern bool SP_EN;                 /* alles außer Deutsch (Spanisch/Portugiesisch fallen auf Englisch zurück) */
extern _Thread_local bool SP_PROTOKOLL;   /* NEU 1.7 (PS5-Test 09.12.2026: "132 entradas found"): Protokollzeilen - T() wie TP() (nie übersetzt) */
/* NEU 1.5 (da_Chris86 01.12.2026): Spanisch und Portugiesisch für die Bedienung. Das Protokoll bleibt Deutsch/Englisch (TP) - die
 * Rückmeldeseite wertet seine Zeilen aus. Übersetzt wird über den englischen Text (Wörterbuch sprachen/es.tsv und pt.tsv -> kern/sprachen_tab.h). */
/* NEU 1.7 (da_Chris86 08.12.2026): dazu Französisch und Italienisch (Wörterbuch sprachen/fr.tsv, it.tsv) */
enum { SP_DE = 0, SP_ENG = 1, SP_ES = 2, SP_PT = 3, SP_FR = 4, SP_IT = 5, SP_AR = 6, SP_RU = 7, SP_PL = 8, SP_TR = 9, SP_ANZAHL = 10 };   /* NEU 1.9: Arabisch, Russisch, Polnisch, Türkisch */
#define SP_ALLE_MAX SP_ANZAHL   /* sp_alle: höchstens so viele Fassungen eines Textes (de, en und jede Übersetzung) */
extern int SP_SPRACHE;
const char *sp_wort(const char *en);        /* englischer Text -> es/pt/fr/it, fehlt die Übersetzung: Englisch */
void        sp_setzen(int s);               /* setzt SP_SPRACHE und SP_EN */
int         sp_aus_kuerzel(const char *k);  /* "de" 0, "es" 2, "pt" 3, "fr" 4, "it" 5, "ar" 6, "ru" 7, "pl" 8, "tr" 9, sonst 1 */
const char *sp_kuerzel(void);               /* "de" / "en" / "es" / "pt" / "fr" / "it" */
const char *sp_name(int s);                 /* "Deutsch", "English", "Español", "Português", "Français", "Italiano", "العربية", "Русский", "Polski", "Türkçe" */
/* NEU 1.7 (Prüfung 642/643): alle Fassungen eines Textes (de, en und die Übersetzungen) - für Muster, die eigene Texte wiederfinden */
int         sp_alle(const char *de, const char *en, const char *aus[SP_ALLE_MAX]);
const char *sp_alle_rx(arena *a, const char *de, const char *en);   /* "(?:…|…)", ohne Leerzeichen am Rand, Regex-Zeichen maskiert */
static inline const char *T(const char *de, const char *en) { return !SP_EN ? de : (SP_SPRACHE >= SP_ES && !SP_PROTOKOLL) ? sp_wort(en) : en; }
static inline const char *TP(const char *de, const char *en) { return SP_EN ? en : de; }   /* Protokoll: nie übersetzt */
#define TW(de, en) de, en   /* NEU 1.5: Text-Paar in einer Tabelle (für sprachen.py sammeln) - übersetzt wird beim Auslesen mit T() */

/* Kleinigkeiten */
bool  txt_gleich(const char *a, const char *b);                 /* ordinal */
bool  txt_beginnt(const char *s, const char *anfang);           /* ordinal */
bool  txt_endet(const char *s, const char *ende);               /* ordinal */
bool  txt_enthaelt(const char *s, const char *teil);            /* ordinal */
int   txt_index(const char *s, const char *teil);               /* ordinal, -1 */
int   txt_letzter(const char *s, char c);                       /* -1 */

/* Groß/klein wie .NET (OrdinalIgnoreCase / ToUpperInvariant): einfache
 * Zuordnung je Zeichen für Latein (inkl. Latin-1, Latin Erweitert-A),
 * Griechisch und Kyrillisch; alle anderen Zeichen bleiben wie sie sind. */
uint32_t zeichen_gross(uint32_t c);
bool  txt_gleich_ci(const char *a, const char *b);
char *a_gross(arena *a, const char *s);
/* UTF-8 lesen: ungültige Bytes zählen als U+FFFD (wie UTF8Encoding in .NET) */
uint32_t utf8_naechstes(const unsigned char **p);

#endif
