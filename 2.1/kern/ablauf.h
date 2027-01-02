/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * ablauf.h - die Bedien-Abläufe aus Fenster.cs (1.0.5), ohne Oberfläche:
 * Suchen, vollständige Bereinigung, "Nur Auswahl löschen", Zusammenfassung,
 * Abschlussfrage mit LÖSCHEN/DELETE, Größen zählen, Löschen, Fertig.
 * Die Fragen und Texte sind WORTGLEICH aus 1.0.5. Die Oberfläche (Fernseher,
 * später Browser) liefert nur die Antworten über die Rückrufe.
 * NEU 1.1: In der Simulation (K->simulation) steht überall deutlich "SIMULATION".
 */
#ifndef KERN_ABLAUF_H
#define KERN_ABLAUF_H

#include "kern.h"

/* Wert für ui.stand(): Balken */
#define ABLAUF_UNBESTIMMT   (-1.0)     /* Balken läuft (IsIndeterminate) */
#define ABLAUF_BALKEN_GLEICH (-2.0)    /* nur Text ändern */

typedef struct ablauf_ui {
    /* FrageWahl(text, titel, sicher, gefaehrlich): true = gefährlicher Knopf. Vorbelegt ist immer "sicher". */
    bool (*frage_wahl)(void *ctx, const char *text, const char *titel, const char *sicher, const char *gefaehrlich);
    /* FrageText(text, titel): eingegebener Text, NULL = abgebrochen */
    const char *(*frage_text)(void *ctx, const char *text, const char *titel);
    void (*log)(void *ctx, const char *zeile);                          /* Log(...) ins Protokoll */
    void (*stand)(void *ctx, const char *text, double prozent);        /* Statuszeile (NULL = Text bleibt) + Balken (0..100 oder ABLAUF_*) */
    /* FertigMeldung(kopf, ok, frei, smText) */
    void (*fertig)(void *ctx, const char *kopf, bool ok, const char *frei, const char *smtext);
    void (*fehler)(void *ctx, const char *text);                       /* FehlerMelden: Meldung an den Nutzer */
    void (*liste_neu)(void *ctx);                                       /* ZeigeBereiche/ZeigeSpeicher neu */
    void *ctx;
    /* NEU 1.9 (Sichern und Wiederherstellen): Meldung mit nur "OK" - ok = false: etwas ging nicht (gelb), sonst Info. NULL = über fertig() */
    void (*meldung)(void *ctx, const char *kopf, bool ok, const char *text);
    /* NEU 1.9 (Schritt D, "Selbst auswählen"): Liste der Sicherung zum Anhaken - zeilen ist ablauf_rueck[n]; der Nutzer ändert nur .wahl.
     * true = "Zurückholen", false = abgebrochen. NULL = Oberfläche kann es nicht (dann wird nichts zurückgeholt). */
    bool (*rueck_wahl)(void *ctx, void *zeilen, int n);
} ablauf_ui;

typedef struct ablauf {
    kern *K;
    ablauf_ui ui;
    volatile bool wahl_neutral;          /* NEU 1.9 (Sichern D): die laufende FrageWahl hat zwei gleichwertige Wege - kein roter Knopf */
    volatile bool sicher_still;          /* NEU 1.9 (da_Chris86 20.12.2026): Sichern ohne Ausnahme fertig - keine Meldung, die Oberfläche geht zur Startseite */
    volatile bool neustart_wunsch;       /* NEU 1.9 (da_Chris86 20.12.2026): nach dem Zurückholen "Jetzt neu starten" gewählt - die Oberfläche startet neu */
    volatile int si_ok, si_fehl, si_da;
    volatile int si_halt;   /* NEU 2.0 (A5, 25.12.2026): Sichern angehalten - so viele Einträge waren noch nicht fertig (kein Fehler) */  /* NEU 2.0 (Test .102 24.12.2026): Ergebnis des letzten Sicherns/Zurückholens für die Rückmeldeseite (statt "0 gelöscht") */
    volatile bool si_bremse;             /* NEU 2.1 (S2): angehalten, weil der Arbeitsspeicher knapp wurde (nicht vom Nutzer) */
    volatile long long si_bytes;         /* NEU 2.0: beim Sichern kopierte Bytes */
    groesse GROSS;                       /* zuletzt gezählte Größe der Auswahl */
    /* Größen im Hintergrund */
    void *hintergrund;                   /* interner Zustand (Faden) */
    volatile int hg_n, hg_gesamt;        /* "Größen werden ermittelt (n von gesamt)" */
    volatile int hg_lw_n[4], hg_lw_ges[4];   /* NEU 2.0 (27.12.2026): dasselbe je Speicher (ORT_*) - für die Balken beim Nachschauen, nur Anzeige */
    void (*groesse_neu)(void *ctx);      /* Oberfläche neu zeichnen, wenn eine Größe dazukam (aus dem Hintergrund-Faden!) */
    void *groesse_ctx;
    /* NEU 1.1: neue "Verbindung" nach einer Simulation (frische Simulationsschicht),
     * damit die Liste danach wieder den echten Stand zeigt. NULL = keine. */
    zugriff *(*neue_verbindung)(void *ctx);
    void *verbindung_ctx;
    /* NEU 1.0.7: direkt vor dem Löschen (nach der Abschlussfrage). Die PS5-App beginnt hier das Protokoll als Datei (protokoll_beginnen,
     * da_Chris86 02.11.2026 15:44 - bis dahin stand hier die Datenbank-Sicherung). false = nicht löschen (Grund im Protokoll). NULL = nichts. */
    bool (*vor_loeschen)(void *ctx);
    void *vor_loeschen_ctx;
    /* NEU 1.0.7 (da_Chris86 31.10.2026 19:28): kurz bevor PS5 Cleanup sich selbst entfernt - das Protokoll sichern. NULL = nichts. */
    void (*vor_selbstweg)(void *ctx);
    void *vor_selbstweg_ctx;
    /* NEU 1.0.8 (Codex-Prüfung 74): direkt vor dem erneuten Nachschauen nach dem Löschen - die Test-Fassung beginnt dort im Mitschnitt
     * eine neue Suche, damit der PC-Nachbau sie getrennt wiedergeben kann. NULL = nichts */
    void (*vor_neusuche)(void *ctx);
    void *vor_neusuche_ctx;
    /* NEU 2.1 (F-126, Prüfung 814 P2-1/P2-2): blendet ein anderes Programm die installierten Spiele aus? was = 0: abwarten, false = sie bleiben ausgeblendet (die Oberfläche
     * hat es gemeldet); 1: ab jetzt mitsehen; 2: Schluss damit, false = sie waren zwischendurch ausgeblendet; 3: melden (nach dem Löschen);
     * 4: wie 0, mitten im Zurückholen; 5: wie 0, beim Nachschauen nach dem Löschen (Prüfung 815 P3: nur der Text der Meldung). NULL = nichts */
    bool (*sichtbar)(void *ctx, int was);
    void *sichtbar_ctx;
    bool liste_fehlt;                    /* NEU 2.1: nach dem Löschen gab es deswegen keine neue Liste */
    volatile bool abbrechbar;            /* gerade läuft Suchen/Zählen: Abbrechen erlaubt (btAbbrechen in 1.0.5) */
    volatile bool spiel_wartet;          /* NEU 2.0 (Prüfung 769 P3-3): Zurückholen wartet, bis ein Spiel ganz geschlossen ist - die Oberfläche zeigt so lange die Arbeitsseite */
    volatile bool loescht;               /* LAEUFT: gerade wird gelöscht - nicht beenden */
    volatile bool schluss_ohne_suche;    /* NEU 1.0.10 (PS5-Test 13.11.2026): am Ende wurde "Beenden" gewählt - das neue Nachschauen nach dem Löschen entfällt */
    volatile bool anhaltbar;             /* NEU 1.0.8 (3.4): der Löschlauf selbst läuft (nicht die Selbstentfernung) - Anhalten möglich */
    /* NEU 1.0.8 (4.5): Stand des Löschlaufs für die Seite "Löschen läuft" - nur Anzeige (im Arbeitsfaden gesetzt, von der Oberfläche gelesen) */
    unsigned lf_seq;                     /* NEU 1.0.8 (Codex-Prüfung 76): Zähler um die lf_-Angaben (ungerade = wird gerade geschrieben) */
    volatile int lf_nr, lf_n;            /* gerade Eintrag lf_nr von lf_n (lf_nr 0 = noch keiner) */
    volatile int lf_fehler, lf_unv;      /* NEU 1.0.8 (Codex-Prüfung 77): Fehler und Unverändertes bis vor diesen Eintrag (für die Anzeige je Zeile) */
    const eintrag *volatile lf_f;        /* der Eintrag, der gerade gelöscht wird */
    volatile long long lf_frei, lf_gesamt;   /* bisher frei geräumt / zusammen (Byte; lf_gesamt -1 = nicht alle Größen bekannt) */
    const char *protokoll_datei;         /* für FehlerMelden ("Das Protokoll liegt hier: ...") */
    const char *sim_hinweis;             /* NEU 1.1: statt "SIMULATION - es wird nichts gelöscht." in Statuszeile/Protokoll (NULL = so lassen) */
    arena *ta;                           /* Speicher der Anzeige-Texte (Oberflächen-Faden), siehe ablauf_texte_frei */
    bool leeren_m2, leeren_usb;          /* NEU 1.0.6: vollständige Bereinigung - wurden M.2/USB mit geleert? (für das Selbst-Entfernen) */
    int selbst_modus;                    /* NEU 28.10.2026: 1 = vollständige Bereinigung (PS5 Cleanup am Ende ohne Frage entfernen), 2 = Auswahl (am Ende fragen) */
    /* NEU 1.0.7 (da_Chris86 03.11.2026 19:09, Rückmeldung per QR-Code): Zahlen des letzten Löschlaufs (bei der Simulation: so wäre es
     * gelaufen) - nur für die Anzeige im QR-Code, keine Namen. rm_da = es gab schon einen Lauf in dieser Sitzung. */
    bool rm_da;
    int rm_gewaehlt, rm_fehler, rm_teilweise, rm_geschuetzt, rm_unveraendert;
    bool rm_abgebrochen;
    groesse rm_frei;                     /* NEU 1.0.8 (4.5): im letzten Lauf frei geräumt ("X frei geräumt") */
    bool tr_gefragt;                     /* NEU 2.1 (F-116): "PS4-Trophäen reparieren?" in diesem Start schon gefragt */
    bool fw_ungeprueft;                  /* NEU 1.9 (Prüfung 736 P3-4): Firmware über PS5C_FW_GEPRUEFT oder nicht lesbar - gesetzt in ablauf_suchen */
    char firmware[16];                   /* E-2912-09: "14.42" (ablauf_firmware) */
} ablauf;

void ablauf_init(ablauf *a, kern *k, const ablauf_ui *ui);
bool ablauf_bereich_nur_einzeln(ablauf *a, int kat);   /* NEU 1.1 */
bool ablauf_verbunden(ablauf *a);                                    /* VERBUNDEN: gültige Liste da */
void ablauf_texte_frei(ablauf *a);                                   /* Anzeige-Texte freigeben (z.B. einmal je Bild) */

/* Die folgenden Anzeige-Funktionen sind für den Oberflächen-Faden. Ihr Speicher kommt aus
 * a->ta (nie aus dem Kern-Speicher). Sie dürfen NICHT aufgerufen werden, während ein Ablauf
 * läuft (dann zeigt die Oberfläche nur Statuszeile und Protokoll) - wie in 1.0.5, wo die
 * Liste während der Arbeit gesperrt ist. Ruft ein Ablauf selbst eine davon auf (Arbeitsfaden),
 * nimmt sie den Speicher des Kerns (F-057, ablauf.c ta_von). */

/* Auswahl wie die Kästchen in 1.0.5 */
void ablauf_eintrag_setzen(ablauf *a, eintrag *f, bool an);          /* Kästchen eines Eintrags */
void ablauf_bereich_setzen(ablauf *a, int kat, bool an);             /* Kästchen eines Bereichs */
/* NEU 1.3 (21.11.2026, Test der Löschliste je Auswahlweg): Haken auf dem Kopf eines Blocks - bis 1.2 nur in app/app.c, jetzt hier, damit
 * Fernseher, Browser und der Test dieselbe Regel benutzen. ablauf_block_nur_einzeln: Teil, den der Block-Haken nicht mit anhakt.
 * ablauf_block_setzen (Block mit mehr als einer Zeile oder "Reste"): alle wählbaren Teile an, die nicht nur einzeln gehen - sind
 * die schon alle an, alles aus. false = nichts geändert (alle Teile gehen nur einzeln, keiner ist gewählt) */
bool ablauf_block_nur_einzeln(const eintrag *f);
bool ablauf_block_setzen(ablauf *a, const pliste *teile);
int  ablauf_bereich_zustand(ablauf *a, int kat);                     /* 0 = nichts, 1 = teilweise, 2 = alles */
bool ablauf_eintrag_gesperrt(ablauf *a, const eintrag *f, const char **grund);   /* nicht anklickbar? + Hinweis (ToolTip) */
const char *ablauf_bereich_kopf(ablauf *a, int kat);                 /* "[1] Spiele & Apps   (12 Einträge · 3,4 GB)" */
/* NEU 2.0 (ui_loesch 27.12.2026): Regel "ganzen Bereich wählen" für eine Liste (Kacheln eines Reiters bzw. eine Kachel unter Weiteres) */
bool ablauf_bereich_frei(ablauf *a, const eintrag *f);
/* NEU 2.1 (Prüfung 818 P1-1): nach "Noch einmal versuchen" - uebrig(c, f) sagt, ob f im letzten Lauf gewählt war und übrig blieb */
void ablauf_nochmal_begrenzen(ablauf *a, bool (*uebrig)(void *c, const eintrag *f), void *c);
void ablauf_liste_bereich_setzen(ablauf *a, const pliste *p, bool an);
int  ablauf_liste_bereich_zustand(ablauf *a, const pliste *p);
bool ablauf_liste_bereich_nur_einzeln(ablauf *a, const pliste *p);
const char *ablauf_eintrag_groesse(ablauf *a, const eintrag *f);     /* "   1,2 GB" oder "" */
const char *ablauf_stand_text(ablauf *a);                            /* AktualisiereStand */
const char *ablauf_zusammenfassung(ablauf *a, bool komplett);        /* Zusammenfassung(komplett) */
const char *ablauf_block_schluessel(arena *ar, const eintrag *f);    /* NEU 1.0.8: Block, zu dem ein Eintrag beim Zählen gehört */

/* Größen im Hintergrund (HintergrundStarten/-Anhalten) */
void ablauf_hintergrund_starten(ablauf *a);
void ablauf_hintergrund_anhalten(ablauf *a);
bool ablauf_loeschen_anhalten(ablauf *a);   /* NEU 1.0.8 (3.4): Löschen nach dem laufenden Eintrag anhalten - false, wenn gerade nichts gelöscht wird */

/* Abläufe - laufen im Arbeits-Faden, fragen über ui.frage_*.
 * Immer über ablauf_starte() aufrufen (wie Starte() in 1.0.5: Abbruch und Fehler). */
void ablauf_lesefehler_ausgeben(ablauf *a);   /* NEU 1.9 (Prüfung 734 P3-3): was beim Lesen nicht ging, ins Protokoll */
void ablauf_suchen(ablauf *a, const char *modell, const char *firmware);
void ablauf_firmware(ablauf *a, const char *firmware);   /* NEU 2.0 (28.12.2026) */
bool ablauf_fw_ungeprueft(const char *firmware);   /* NEU 1.9 (Prüfung 737 P3-2): über PS5C_FW_GEPRUEFT, leer oder nicht lesbar = ungeprüft */   /* Teil "Suchen" aus Verbinde() */
void ablauf_komplett(ablauf *a);                                      /* KomplettAblauf */
void ablauf_auswahl(ablauf *a);                                       /* AuswahlAblauf */
void ablauf_deinstallieren(ablauf *a);                                /* NEU 1.4: PS5 Cleanup deinstallieren (fragt zuerst) */
typedef struct { ablauf *a; const char *modell, *firmware; } ablauf_suchauftrag;
void ablauf_starte(ablauf *a, void (*fn)(void *), void *arg);         /* Starte(ablauf) */

/* NEU 1.9: Sichern und Wiederherstellen (ablauf_sichern.c) */
typedef struct { const char *wurzel; int ort; long long frei; bool hat_sicherung; } ablauf_ziel;   /* /mnt/usbN oder M.2 */
typedef struct { si_eintrag *e; const char *ordner; int zustand; bool wahl; int stand; bool erneut; bool kein_konto; int zustand_davor; } ablauf_rueck;      /* Zeile beim Zurückholen (SI_*); stand 0 neuester, 1 der davor (NEU 1.9); erneut: aus einem unterbrochenen Zurückholen;
                                                                                                                                       * kein_konto (NEU 2.0): das Konto des Eintrags gibt es auf der Konsole nicht mehr - nie angehakt, kommt nicht zurück;
                                                                                                                                       * zustand_davor (NEU 2.0, Prüfung 752): Zustand der Konsole gegenüber dem Stand davor (SI_*, -1 nicht lesbar; 0 ohne Stand davor) */
/* NEU 2.0 (Prüfung 752 "Schon da + Stand davor"): Zustand gegenüber dem Stand, der zurückkommt (stand 1 = der davor) - für Anzeige und die Frage
 * "Neueres überschreiben?"; zustand bleibt der Vergleich mit dem neuesten Stand */
int  ablauf_rueck_zustand(const ablauf_rueck *z);
/* NEU 2.0 (Zusatz zu Prüfung 752, D): Text eines gesicherten Eintrags für den Bildschirm - " – Konto N" wird zum Namen, auch bei Aufnahmen
 * (Konto aus der Kontoangabe der Sicherung, ihr Schlüssel nennt keins) */
const char *ablauf_text_konto(arena *ar, const si_eintrag *e);
const char *ablauf_sicherung_aufn(arena *ar, const si_eintrag *e);   /* F-056: Kennung des Vorschaubilds einer gesicherten Aufnahme ("AUF...") oder NULL */
const char *ablauf_sicherung_konto(arena *ar, const si_eintrag *e);   /* NEU 2.0 (F-049): Konto einer gesicherten Aufnahme (8 Hex) oder NULL */
int  ablauf_sicherung_ziele(ablauf *a, ablauf_ziel *z, int max);                 /* eingehängte Ziele mit freiem Platz */
/* NEU 1.9 (Sichern D: "Letzte Sicherung", Hinweis nach einer Bereinigung): kurzer Blick auf die neueste Sicherung - nur lesen, keine Prüfsummen.
 * ziele: gefundene Ziele (USB/M.2); zeit 0 = keine Sicherung; fehlt: Einträge, von denen auf der PS5 kein einziger Pfad mehr da ist */
typedef struct { bool geprueft; int ziele; long long zeit; int ort, eintraege, fehlt, pruefbar; bool si_unterbrochen, zu_unterbrochen, unlesbar, neuer_version; } ablauf_ueberblick;   /* unlesbar/neuer_version: Prüfung 729 P2-2 */   /* pruefbar: NEU 1.9 (Prüfung 719 P2-3) - so viele wurden auf "fehlt" geprüft */   /* 1.9: letzter Lauf unterbrochen (Neustart) */
void ablauf_sicherung_ueberblick(ablauf *a, ablauf_ueberblick *u);
long long ablauf_gesichert_am(const char *schluessel);   /* NEU 2.0 (B12): Zeit des Stands in der neuesten Sicherung, 0 = nicht gesichert (nur Anzeige) */
void ablauf_sicherung_loeschen(ablauf *a);
const char *ablauf_bild_sicherung(const char *id);   /* NEU 2.0 (Punkt 8): wo das Bild eines Spiels ohne Kachel in der Sicherung liegt ("pfad\nab\nlänge\ntyp"), NULL = nirgends */
const char *ablauf_bilder_ordner(void);   /* NEU 1.9: <Sicherung>/bilder (Kachelbilder für fehlende Apps), "" = keine */   /* NEU 1.9: die Sicherung dieser PS5 ganz löschen (nach "LÖSCHEN") */
const char *ablauf_sicherung_ordner(ablauf *a, const char *wurzel);             /* <wurzel>/PS5-Cleanup-Sicherung/<Konsole> */
void ablauf_sichern(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt);          /* fragt nur, wenn USB und M.2 da sind */
int  ablauf_rueck_liste(ablauf *a, const char *wurzel, ablauf_rueck **aus, const char **grund);   /* -1 = Sicherung nicht lesbar */
void ablauf_rueck_frei(void);   /* NEU 1.9: Speicher der letzten Liste zum Zurückholen frei - nur wenn sie zu ist und kein Auftrag läuft */
void ablauf_wiederherstellen(ablauf *a, ablauf_rueck *z, int n);               /* holt die angehakten Zeilen zurück */
void ablauf_fehlendes_zurueck(ablauf *a);                                       /* NEU 1.9 (D): Ziel finden, Liste, Rückfrage, zurückholen */
void ablauf_trophaeen_pruefen(ablauf *a);                                      /* NEU 2.1 (F-116): nach dem Nachschauen - passt Sonys Liste der PS4-Spiele zu den Trophäen? Sonst fragen und reparieren */
void ablauf_selbst_zurueck(ablauf *a);                                          /* NEU 1.9 (D): wie oben, der Nutzer hakt selbst an (rueck_wahl) */
/* NEU 1.9 (da_Chris86 19.12.2026: "macht es so Sinn?" - die Seite Sichern zeigte "Sichern (270)", kopiert wurden dann 13): Vergleich vor dem
 * Sichern, nur lesen - je Eintrag neu/geändert/gesichert und die Größe, dazu das Ziel und sein freier Platz. Dieselbe Prüfung wie Schritt 1
 * von ablauf_sichern (Pfade, Stand auf der Konsole, Vergleich mit dem letzten gesicherten Stand). */
typedef struct { const char *schluessel; int zustand; long long bytes, zeit; int dateien; } ablauf_vorschau_e;   /* zustand: SI_FEHLT neu, SI_ANDERS geändert, SI_GLEICH gesichert, -1 nicht alles lesbar, 0 nichts da */
typedef struct { bool ok; int ort; long long frei; ablauf_vorschau_e *e; int n; } ablauf_vorschau;   /* ok: ganz verglichen (nicht abgebrochen, Ziel und Liste lesbar) */
void ablauf_sicherung_vorschau(ablauf *a, arena *aus, ablauf_vorschau *v);
/* NEU 1.9 (da_Chris86 19.12.2026: "Der User soll schon wissen oder sehen, wie schnell die Daten auf die SSD geschrieben werden"): Stand beim
 * Sichern/Zurückholen für die Seite "Wird gesichert" - die Oberfläche liest in einem anderen Faden (Kopie unter Sperre) */
typedef struct { char name[160]; const eintrag *f; char kennung[10]; long long bytes; int zustand, dateien; const char *schl; } ablauf_si_zeile;   /* schl: NEU 2.0 (.43 26.12.2026) nur beim Zurückholen - Schlüssel des Eintrags (RUECK_AR, gilt, solange der Auftrag läuft) */   /* dateien: NEU 21.12.2026 */   /* zustand 0 wartet, 1 läuft, 2 fertig, 3 Fehler */
typedef struct { bool aktiv; int art, phase, n, i, fertig_n, fehler, gleich, ort; long long ges, fertig, e_ges, e_fertig, frei, start_ms; bool ab; int e_dn, e_df; } ablauf_si_fort;   /* e_dn/e_df: Dateien des laufenden Eintrags (e_df -1 = unbekannt), NEU 21.12.2026 */   /* art 1 sichern, 2 zurückholen; phase 0 prüfen, 1 kopieren */
bool ablauf_si_fort_lesen(ablauf_si_fort *f, ablauf_si_zeile *z, int von, int max, int *zn);   /* false = kein Lauf */
extern const char *ablauf_version;   /* NEU 2.1: Versionsnummer, die neue Sicherungen nennen (setzt das Programm) */
extern void (*ablauf_wach_halten)(void);
#define ABLAUF_SI_RESERVE (256LL * 1024 * 1024)   /* NEU 1.9: so viel bleibt auf dem Ziel einer Sicherung immer frei */   /* NEU 1.9: Konsole wach halten (PS5: sceSystemServicePowerTick), NULL = nichts */

#endif
