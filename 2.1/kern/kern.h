/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern.h - die Klasse Kern aus 1.0.5 (Kern.cs, Suche.cs, Ausfuehren.cs).
 * Felder und Funktionen tragen dieselben Namen wie in C#.
 */
#ifndef KERN_KERN_H
#define KERN_KERN_H

#include <string.h>
#include "basis.h"
#include "hilfen.h"
#include "sitzung.h"

/* Konstanten aus Kern.cs (als Text-Makros, damit die Muster wie in C#
 * durch Aneinanderhängen entstehen) */
#define KERN_VERSION   "1.0.6"
#define M2             "/mnt/ext1"
#define SYS_META       "/system_data/priv/appmeta"
#define SM_ORDNER      "/user/data/shadowmount"
#define USB_ERW        "/mnt/ext0"
/* NEU 1.0.9 (08.11.2026, Nachprüfung im Quellcode: ShadowMountPlus src/sm_image.c, kstuff-lite ps5-kstuff-ldr/src/image.c): Endungen der
 * Spiel-Abbilder, die eingehängt werden (die Datei muss bleiben). .ufs ist UFS wie .ffpkg (kstuff-lite) und fehlte bis 1.0.8 überall. */
#define ABBILD_ENDUNGEN "exfat|ffpfs|ffpfsc|ffpkg|pfs|img|ufs"

/* class Eintrag (Kern.cs) */
/* E-2912-08/-09: Teil der Sicherung (Ordner PS5-Cleanup-Sicherung) - eine Konsole, darin je Konto, die Apps und Aufnahmen ohne Kontoangabe. Nur Anzeige,
 * immer gesperrt. name und id (Account-ID) stehen nur am Bildschirm und in der Sicherung selbst, nie im Protokoll und nie in der Rückmeldung */
enum { SICH_KONTO = 0, SICH_APPS, SICH_AUFN, SICH_GANZ };   /* SICH_GANZ: Inhaltsliste nicht lesbar */
typedef struct {
    const char *ordner, *wo; bool eigene; int art;   /* wo: ganzer Pfad des Ordners dieser Konsole; art: SICH_* */
    const char *konto, *name, *id, *geraet;          /* konto: Nummer auf ihrer PS5 (/user/home/<Nummer>); geraet: "PS5 Pro · 14.23", "" = steht nicht in der Sicherung */
    int n; long long zeit; const char *inhalt;       /* inhalt: die ersten Spiele/Apps darin */
    bool folge;                                      /* nicht der erste Teil seiner Sicherung - Zahlen wie "Gesperrt: n" zählen sie einmal */
} sich_teil;
typedef struct eintrag {
    const sich_teil *Sich;
    sliste Pfade, PfadeBasis;
    int Kat;
    const char *Text, *TextBasis;
    bool Wahl;
    bool SiWahl;               /* NEU 1.9 (Umbau 19.12.2026): beim Sichern angehakt - eigener Haken, die Löschauswahl (Wahl) bleibt unberührt */
    const char *Quelle;
    sliste QuelleMit;          /* NEU 1.9 (Prüfung 719 P2-2): geht mit der Spieldatei (Quelle) - Fake-Lizenz eines ShadowMount-Spiels; quelle_davor */
    bool Gesperrt;
    const char *Gruppe;        /* NULL = gehört zu keinem Spiel */
    const char *Teil;          /* "Spiel" / "Update" / "DLC" / NULL */
    bool Paket;                /* Trophäen-Liste eines noch installierten Spiels */
    bool NurLeer;              /* leerer M.2-Ordner: nur RMD */
    bool OhneDatei;            /* NEU 2.0 (E-2912-02): Aufnahmen-Ordner eines Spiels ohne eine einzige Datei darin - es gibt nichts zu sichern */
    bool StartRest;            /* NEU 1.1: Startordner /system_ex/app/<Kennung> ohne Kachel - vor dem Löschen live bei Sony nachgefragt */
    bool Kachel;               /* betrifft eine Kachel -> ShadowMount vorher anhalten */
    bool SmTipp;               /* ShadowMount-Spiel, dessen Kachel mitgeht */
    bool UsbAppTeil;           /* NEU 1.4 (28.11.2026): Teil einer App auf dem USB-Stick ohne Sammlung darin (Codex-Prüfung 567) - geht mit dem Block-Haken der App mit */
    bool NurEinzeln;           /* NEU 1.1: nur einzeln wählbar - nie über "ganzen Bereich wählen"; in der vollständigen Bereinigung nur auf ausdrücklichen Wunsch (Jailbreak-Frage) */
    int KontoNr; const char *Konto;   /* NEU 2.0 (Arbeitsplan Punkt 9 d): Konto (Ordner /user/home/<Konto>), nur wenn die Konsole mehrere Konten hat -
                                      * die Zeile trägt " – Konto N" (Protokoll), die Anzeige setzt den Namen ein (kern_zeile_anzeige) */
    /* NEU 2.0 (B5/B10, da_Chris86 25.12.2026): eine Aufnahme (Screenshot/Video) als eigener Eintrag im Block ihres Spiels (kern_suche.c
     * aufnahmen_einzeln, aufnahme_bloecke). Nur Anzeige und Reihenfolge - was gelöscht wird, sind die Pfade wie bei jedem Eintrag. */
    const char *AufnSpiel;     /* Kennung des Spiels (ein Block je Spiel), NULL = keine einzelne Aufnahme */
    const char *AufnDetail;    /* das Stück hinter dem Spielnamen (" – Screenshot vom ...") - ohne es heißt der Block */
    const char *AufnBild;      /* Kennung des Vorschaubilds ("AUF" + 12 Hex, Pfad in k->AUFN_BILD), NULL = keins */
    const char *AufnVorschau;  /* Pfad des Vorschaubilds (JPEG, sonst JPEG XR) */
    long long AufnZeit;        /* JJJJMMTThhmmss aus dem Dateinamen - neueste zuerst */
    bool AufnTrophae;          /* hängt an einer Trophäe (Sonys Liste, sonst .ext) - steht nach den eigenen Aufnahmen */
    bool AufnVideo;
    bool NurKachel;            /* F-071: installiertes Spiel, in dessen Ordner keine Spieldatei liegt (nur Kachelbild und sce_sys) - nur Anzeige */
    bool AufnRest;             /* NEU 2.0 (B5/B10): "Reste ohne Aufnahme" eines Spiels (Begleitdateien/Vorschaubilder ohne ihre Aufnahme) */
    struct eintrag *BlockKopf;  /* Kopf des Blocks (aufnahme_bloecke, 2.0 B9: spielstand_bloecke), NULL = selbst Kopf / kein solcher Block */
    const char *JbName;        /* NEU 2.0 (Arbeitsplan Punkt 9 c): Name des Jailbreaks aus seiner Kachel (z. B. "ElNino") - geht vor dem Namen aus dem Pfad */
    bool Jailbreak;            /* NEU 1.1 (Anforderungen 27.10.2026): möglicher Jailbreak-Einstieg - einzeln löschbar, bei der vollständigen Bereinigung wird gefragt */
    const char *SperrGrund;    /* NEU 1.1: eigener Grund, warum gesperrt (NULL = Game Compressor wie 1.0.5) */
    const char *BackportId;    /* NEU 1.8 (Trockenlauf 10.12.2026): Backport dieses Spiels (Kennung) - gesperrt nur, solange das Spiel bleibt */
    bool BpBleibt;             /* NEU 2.1 (Prüfung 824 P1-1): "Noch einmal versuchen" nach "Alles bereinigen" ohne M.2 - der Backport dort bleibt, bis das Spiel neu angehakt wird */
    bool BpMit;                /* NEU 1.8: Backport wurde freigegeben, weil sein Spiel gerade mit gelöscht wird (kern_bp_zuruck sperrt wieder) */
    /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md): PS4-Trophäen eines Kontos gehen nur zusammen -
     * Fortschritt aller PS4-Spiele (trophy/data/NPWR...), Gesamtzähler (trophy/data/sce_trop) und die Listen dieser Spiele (/user/trophy/conf).
     * Fehlt sonst ein Teil, zeigt die PS5 "Laden nicht möglich" in der Trophäen-Übersicht, und ein PS4-Spiel kann beim Start hängen. */
    const char *Ps4TrKonto;    /* Teil (Fortschritt, Gesamtzähler): Konto, zu dessen PS4-Trophäen er gehört (NULL = keiner) */
    sliste Ps4TrKonten;        /* Liste (Ps4TrListe): alle Konten mit Fortschritt für dieses Spiel - sie geht erst, wenn deren PS4-Trophäen alle mitgehen */
    int  Ps4TrSpiele;          /* beim Gesamtzähler: so viele PS4-Spiele mit Fortschritt hat das Konto */
    bool Ps4TrListe;           /* Trophäen-Liste eines PS4-Spiels, für das ein Konto Fortschritt hat - gesperrt, geht nur mit den PS4-Trophäen */
    bool TrFortschritt;        /* Prüfung 788 P3-1: zu dieser Trophäen-Liste hat ein Konto Fortschritt - auch wenn sie nur an einer Stelle liegt, die nicht gesperrt wird */
    const char *Ps5TrListe;    /* NEU 1.9 (.102 20.12.2026): Liste eines PS5-Spiels mit Fortschritt (Listen-Nummer) - gesperrt, geht nur mit dem ganzen Fortschritt */
    bool Ps4TrMit;             /* so eine Liste wurde freigegeben, weil die PS4-Trophäen ihres Kontos gerade mitgehen (kern_ps4tr_zuruck sperrt wieder) */
    bool Ps4TrPaket;           /* die vollständige Bereinigung hat die Liste eines installierten Spiels freigegeben - bleibt frei, solange alle Teile gewählt sind */
    /* NEU 1.9 (16.12.2026, Test auf der .102): ein PS4-Spiel einzeln - PS5 Cleanup trägt es selbst aus der Spiele-Liste im Gesamtzähler aus
     * ("SITE PS4TR", app/plattform_ps5.c). Nur gesetzt, wenn das geht (PS5, Konto ohne erspielte PS4-Trophäen); sonst NULL = nur zusammen. */
    const char *Ps4TrSpiel;    /* Fortschritt eines PS4-Spiels, einzeln wählbar: seine Listen-Nummer NPWRxxxxx_xx */
    long long Bytes; int Dateien; int Ordner; bool HatGroesse;
    int Ort;                   /* NEU 1.0.6: wo die Daten liegen (ORT_*) - steht vorne im Text, entscheidet bei der vollständigen Bereinigung */
    const char *KachelId;      /* NEU 1.0.6 (da_Chris86 28.10.2026): Eintrag mit Kachel im PS5-Menü - Kennung für Sonys Deinstallation (NULL = keine) */
    const char *KachelOrdner;  /* NEU 1.0.6: App-Ordner dieser Kachel (/user/app/ID bzw. /mnt/extN/user/app/ID) */
    /* NEU 1.0.7 (Grundlage da_Chris86 31.10.2026 13:12, doku/PLAN_1.0.7.md): Art des Eintrags -> Ampel und kurzer Satz in der Zeile */
    int Art;                   /* ART_* (kern_arten_setzen am Ende der Suche) */
    bool Rot;                  /* endgültig weg -> nie über "ganzen Bereich wählen", nur einzeln (die vollständige Bereinigung bleibt wie sie ist) */
    const char *PlSpiel;       /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12-15:27): Kachel, Starter oder Spieldateien eines Playden-Spiels - seine
                                * Kennung FAKE78xxx (kern_suche.c playden_spiele). Gewählt geht das ganze Spiel zusammen (kern_abhaengige_mitnehmen) */
    bool   PlImport;           /* NEU 2.1 (F-135): Spieldateien eines selbst in Playden importierten Spiels - die Dateien gehören dem Nutzer, neu herunterladen geht nicht */
    bool   PlBleibt;           /* NEU 2.1 (Prüfung 817 P2-2): der Nutzer hat nur bei diesem Ordner den Haken weggenommen (kern_pl_eigener_ordner) - Kachel und Eintrag in
                                * Playden gehen trotzdem, wie bei Playdens eigenem "Remove". Gilt, solange noch ein anderer Teil des Spiels gewählt ist.
                                * Ebenso nach "Noch einmal versuchen" für das, was auf einer behaltenen M.2 liegt (ablauf_nochmal_begrenzen) */
    const char *PlSpst;        /* NEU 1.0.10: Spielstände eines Playden-Spiels im Bereich Spielstände - Kennung, "" = Spiel nicht mehr installiert */
    const char *PlNurListe;    /* NEU 1.0.10 (da_Chris86 12.11.2026 20:06): Playden-Spiel, von dem nur noch der Eintrag in Playdens Listen übrig ist (Kachel und
                                * Spieldateien nachweislich weg) - Kennung FAKE78xxx. Keine Datei: gelöscht wird nur der Eintrag (playden_austragen) */
    bool PlaydenStarter;       /* NEU 1.0.10: SmDatei = Starter eines Spiels, das Playden angelegt hat (kern_suche.c playden_starter_markieren) - gelb */
    const char *KrakenId;      /* NEU 1.3 (Wächter 18.11.2026): Spieldatei bzw. Spielordner, aus dem Kraken Mount das Spiel mit dieser Kennung startet
                                * (laut seinem Zwischenspeicher, kern_suche.c kraken_spiele) - das Spiel selbst, kein Installationsrest: rot */
    const char *KrakenName;    /* NEU 1.3: Name dieses Spiels (Kachel) für die Zeile "<Name> – Spieldatei (Kraken Mount)"; NULL = Kennung */
    const char *KrakenWer;     /* NEU 1.3 (20.11.2026): Programm mit Kraken-Aufbau, das das Spiel startet ("Kraken Mount", "TITAN CORE"); NULL = Kraken Mount */
    sliste KrakenNotiz;        /* NEU 2.1 (F-127): Notizordner von Kraken Mount/TITAN CORE zu diesem installierten Spiel - steht bei seinem Programm, geht mit dem Spiel mit */
    bool SmDatei;              /* Spieldatei eines ShadowMount-Spiels als eigene Zeile - wird nie selbst gelöscht: ist sie gewählt,
                                * nimmt die Kachel (SmKachel) beim Löschen die Spieldatei mit ("Spiel + Kachel") */
    struct eintrag *SmKachel;  /* bei SmDatei: der Kachel-Eintrag, zu dem die Spieldatei gehört */
    const char *SmAppDaten;    /* NEU 1.1 (Codex-Prüfung 345): bei der ShadowMount-Kachel ihr App-Datenspeicher /user/download/<ID> (geht bei "Spiel + Kachel" mit,
                                * quelle_davor) - bei der Suche ermittelt, damit Größe und Vorschau ihn kennen (NULL = keiner) */
    const char *RestVon;       /* NEU 1.6 (Prüfung 630): Rest eines aufgeklappten Programmordners /user/data/<X> - Art und Schutz wie der Ordner, Name bleibt der eigene Pfad */
    const char *SammelName;    /* NEU 1.6 (Prüfung 628): Anzeigename eines Sammel-Eintrags (prog_daten_zusammen), sonst NULL */
    const char *SelbstName;    /* NEU 1.9 (kern_suche.c selbst_name): Programmname, den ein Ordner ohne Besitzer in seinen eigenen Dateien nennt - nur Anzeige */
    bool AusOrdner;            /* NEU 1.9 (kern_suche.c datenordner_aufteilen): ein Ding aus dem Sammelordner eines Datenordners (ToolOrdner) - eigener Eintrag */
    const char *ToolOrdner;    /* NEU 1.0.7: Tool-Ordner, dessen Inhalt ohne eingeblendeten Spielordner (folder-source) einzeln in Pfade steht */
    struct eintrag *ToolKachel; /* NEU 1.0.7 (PS5-Test 01.11.2026): Daten-Eintrag unter seiner Tool-Kachel - ist die Kachel mit angehakt und bleibt sie, bleiben auch die Daten */
    int KatHer;                /* NEU 1.0.7 (PS5-Test 02.11.2026, "ein Block pro Kachel"): Bereich, aus dem der Eintrag unter seine Kachel
                                * gezogen wurde (0 = nicht verschoben) - die Art richtet sich weiter nach dem, was er ist */
    int ListeNr;               /* NEU 1.0.7 (PS5-Test 02.11.2026, DRIVECLUB + Bikes): Nummer der Trophäen-Liste, wenn ein Spiel mehrere hat (0 = nur eine) */
    int SidKaputt;             /* NEU 1.0.7 (PS5-Test 02.11.2026, Red Dead Redemption 2): so viele kaputte Zusatzinhalt-Angaben hat dieses Spiel */
    const char *WichtigWas;    /* NEU 1.0.7 (PS5-Test 03.11.2026): Daten-Ordner eines Tools mit Unterordnern/Dateien wie roms, keys, saves,
                                * Mcd001.ps2 - kurzer Satz ("vermutlich eigene Spiele oder Spielstände"), NULL = nichts gefunden */
    const char *WichtigFund;   /* die gefundenen Namen dazu ("roms, keys") */
    const char *WichtigPfad;   /* NEU 2.1 (Prüfung 823 P3-2): in welchem Pfad des Eintrags das gefunden wurde (NULL = im ersten) */
    bool WichtigEigen;         /* NEU 2.1 (Prüfung 822 P3-2): rot wegen seines Inhalts, das Programm ist nicht bekannt - auf USB und erweitertem Speicher steht im Protokoll kein Name */
    /* NEU 1.0.8 (Arbeitsplan 2.3): Tool ohne Kachel (nanoDNS, zftpd) - die Payload-Datei steht unter dem Daten-Ordner desselben Tools.
     * Nur Anzeige: anders als ToolKachel hängt beim Löschen nichts daran, jede Zeile behält ihren eigenen Haken */
    struct eintrag *Begleit;   /* bei der Payload-Datei: der Daten-Ordner, unter dem sie steht */
    const char *BildDatei;     /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 16:00: "shadowmount – Einstellungen", "gt7p" und Hochgeladenes im Payload Manager ohne
                                * Bild): Programmdatei, deren Kachelbild (BILD_ORT, kern_elf_bildschluessel) für diesen Eintrag steht - nur Anzeige */
    const char *HochName;      /* NEU 1.3: selbst hochgeladenes Programm in der Ablage eines Payload-Verwalters - Name seiner Programmdatei (statt des Pfads) */
    const char *AblageVon;     /* NEU 1.8: so eine Datei ist dieselbe wie ein Programm im Ordner dieser App (Name der App) - nicht von dir hochgeladen */
    const char *Bezug;         /* NEU 1.3 (da_Chris86 21.11.2026 19:11): Zusammenhang mit einem Jailbreak-Einstieg - zusätzlicher Satz für den
                                * Kasten und die Warnung beim Anhaken (Elf Launcher <-> WK Store). NULL = keiner. */
    const char *BezugWarnung;  /* kurze Fassung für die Warnung beim Anhaken */
    const char *Achtung;       /* NEU 1.9 (da_Chris86 20.12.2026, GitHub #9): Warnung im Kasten ("Achtung") und kurz beim Anhaken - Store-Bildercache, USB-Infos */
    bool SonyKachel;           /* NEU 2.0 (E-2712-24): Kachel ohne Dateien, die Sony selbst liefert (Bild in push_resource) - gelöscht ist sie weg, nicht "nichts geht verloren" */
    bool AussenSpiel;          /* NEU 1.9 (20.12.2026): MitApp-Daten (intern) eines Spiels auf dem erweiterten Speicher - "Alles bereinigen" nimmt sie mit, das Spiel bleibt;
                                * 2.0 (Abgleich 1.9, E5): auch "Store-Bilder: <Spiel>" (1.9 nahm den ganzen Store-Bildercache) */
    unsigned char MitApp;      /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 15:49/15:59): Daten, die das System oder ein Tool je App unter ihrer Kennung führt
                                * und die im Block der App stehen (ToolKachel): 1 = Web-Zwischenspeicher - geht mit der App mit, einzeln wählbar;
                                * 2 = ps4mount-Daten - gehen NUR zusammen mit dem Spiel (allein gelöscht bliebe ein Spiel ohne Einbindung) */
    bool BelegId;              /* NEU 1.9 (22.12.2026): erkannt über ein Programm, das mit der KENNUNG der Kachel zu ihr gehört (nicht nur über den Namen) -
                                * dann ist es belegt: kein "erkannt, nicht bewiesen" (Anzeige; Haken und Löschen wie bei Erkannt) */
    bool Erkannt;              /* NEU 1.0.10 (da_Chris86 14.11.2026 01:21): Daten-Ordner, den das Rezept einer App mit Kachel zuordnet ("erkannt, nicht
                                * bewiesen") - steht nur zur Anzeige in ihrem Block (Begleit), behält seinen eigenen Haken (der Haken am Block nimmt
                                * ihn nicht mit) und hängt beim Löschen an nichts */
    const char *BlockName;     /* beim Daten-Ordner: Name des Blocks ("nanoDNS"), NULL = kern_name */
    bool OhneKachel;           /* beim Daten-Ordner: Kopf eines Blocks "Tool ohne Kachel" */
    pliste Doppelt;            /* NEU 1.0.8 (Arbeitsplan 2.4): die anderen Kopien desselben Spiels (installiert oder Spieldatei) - leer = keine */
    /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12, da_Chris86: jede PKG-Datei steht dort, wo das steht, was sie installiert): Angaben einer
     * Installationsdatei (PKG) - aus dem Kopf der Datei, sonst aus dem Dateinamen. PkgArt 0 = keine PKG-Datei. */
    int PkgArt;                /* PKG_SPIEL, PKG_UPDATE, PKG_DLC, PKG_APP */
    const char *PkgId;         /* Spielnummer (CUSA12345), NULL = unbekannt */
    const char *PkgTitel;      /* Name aus dem PKG bzw. aus dem Dateinamen ("" = keiner) */
    const char *PkgVer;        /* Version eines Updates bzw. Name eines Zusatzinhalts ("" = keine) */
    int PkgAnzahl;             /* so viele PKG-Dateien stehen in dieser Zeile (viele gleicher Art auf einem Speicher: eine Zeile, PKG_EINZELN_MAX) */
    long long PkgBytes;        /* Größe laut Ordnerliste (nur für "doppelt") */
    const char *PkgNotiz;      /* 1.0.10: zweiter Pfad = ps4mounts Notiz origin.txt neben dieser app.pkg (merke_pkg_ordner), sonst NULL */
    long long *PkgGroessen;    /* zusammengefasste Zeile: Größe je Pfad (wie PfadeBasis) - für "doppelt" (Codex-Prüfung 83) */
    bool PkgOhneSpiel;         /* Kopf eines Blocks "<Spiel> · nicht installiert" */
    const char *PkgOhneTitel;  /* NEU 2.0 (Konsolentest .43 26.12.2026, "L.A. Noire · ni…" auf der Kachel): beim Kopf (PkgOhneSpiel) der Name OHNE
                                * " · nicht installiert" - der Zustand steht in PkgOhneSpiel bzw. ktitel.nur_pkg; BlockName behält den Zusatz
                                * (Protokoll, Liste, pkg_zum_programm) */
    bool PkgSpielFehlt;        /* NEU 1.0.8 (PS5-Test 07.11.2026): steht im Block seines Spiels bzw. seiner App, davon ist aber nur ein Rest da
                                * (Kachel mit leerem App-Ordner, tote ShadowMount-Kachel) - eigener Text, rot wie jede PKG-Datei */
    bool PkgOffen;             /* Codex-Prüfung 90: Ordner, in dem PKG-Dateien nicht gesucht werden konnten (zu viele Dateien, zu tief, nicht
                                * lesbar) - er kann PKG-Dateien enthalten: rot, nur einzeln (wie eine PKG-Datei) */
    bool RestWichtig;          /* NEU 1.9 (Prüfung 678 P3-5): Rest eines zerlegten Datenordners, in dem Mehrdeutiges (zu zwei Dingen) blieb */
    bool RestZerlegt;          /* NEU 1.9 (Prüfung 681 A-1a): Rest eines zerlegten Datenordners - kein "nichts Eigenes" im Kasten */
    const char *DbKopie;       /* NEU 2.0 (E-3012-03): Kopie von Sonys App-Datenbank in einem Unterordner eines Programms - Name des Programms, das sie angelegt hat */
    bool EtaLeer;              /* NEU 1.9 (Regel 1c): /data/etaHEN mit nichts als dem leeren Ordner games (ShadowMount+ legt ihn an) */
    bool WichtigLeer;          /* NEU 1.0.8 (Befund 2): bekannter wichtiger Ordner (etaHEN ...), nachweislich ohne Datei mit Inhalt */
    unsigned char UsbKopie;    /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53): Ordner, den die Konsole auf einem USB-Laufwerk anlegt - was darin liegt (USB_KOPIE_...) */
    unsigned char StoreTeil;   /* NEU 1.0.9 (#145): Teil einer App in den Ordnern von ProsperoStore (STORE_*), 0 = keiner (kern_suche.c merke_store) */
    bool Privat;               /* NEU 1.0.9 (da_Chris86 08.11.2026), aufgenommen 1.0.10: enthält private Daten eines Programms - nur als dessen Benutzer
                                * lesbar (kern_privat.c, zugriff_datei.c Besitzer-Wechsel); Zeile "mit privaten Daten", Erklärung im Kasten */
    const char *RepoName;      /* NEU 1.0.10 (da_Chris86 13.11.2026): Ordner eines Programms, das ein Payload-Verwalter aus einer Quelle geladen hat
                                * (/user/data/<Verwalter>/payloads/repo/<Name>@<Quelle>) - der Name; steht im Block desselben Programms (kern_suche.c) */
    const char *RepoDatei;     /* NEU 2.0 (da_Chris86 26.12.2026 22:29, .43: "pldmgr/pay..." als Kachelname): die EINE Programmdatei im Download-Ordner -
                                * die Zeile heisst wie sie, wie bei HochName (1.3); der Text (Protokoll) behaelt den Pfad */
} eintrag;
enum { PKG_KEINE = 0, PKG_SPIEL, PKG_UPDATE, PKG_DLC, PKG_APP };
/* NEU 1.0.7/1.7, seit 1.9 hier (kern_art.c wichtiger_inhalt, kern_suche.c datenordner_aufteilen): Namen von Sammelordnern eines Programms,
 * die vermutlich Unersetzliches enthalten (eigene Spiele, Spielstände, Sicherungen) */
#define WICHTIG_ORDNER_RX "^(roms?|saves?|save_?data|savedata|memcards?|memory ?cards?|keys|games|backups?|sicherungen?|save_?exports?|savexports?|dumps?)$"
enum { USB_KOPIE_AUFNAHMEN = 1, USB_KOPIE_SPIELSTAENDE = 2, USB_KOPIE_SICHERUNG = 4, USB_KOPIE_WINDOWS = 8 };   /* NEU 1.5: 8 = FOUND.000 der Windows-Laufwerksprüfung */   /* NEU 1.0.8: eintrag.UsbKopie */
/* NEU 1.0.9 (#145): eintrag.StoreTeil - aufgehobene Fassung (previous, backup), Rest einer Arbeit (trash, staging), Beleg (receipts) */
enum { STORE_FASSUNG = 1, STORE_REST = 2, STORE_BELEG = 3 };
/* NEU 1.0.7: Arten der Einträge (nur Anzeige und Auswahl-Regeln - Pfade und Schutz bleiben unberührt) */
enum {
    ART_SONST = 0,
    ART_SPIEL, ART_APP, ART_UPDATE, ART_DLC, ART_SM_KACHEL, ART_SM_DATEI, ART_SM_TOT, ART_ABBILD,
    ART_SPIELSTAND,
    ART_TR_FORTSCHRITT, ART_TR_ZAEHLER, ART_TR_LISTE, ART_TR_LISTE_REST, ART_TR_DATEN,
    ART_AUFNAHMEN, ART_AUFNAHME_UNFERTIG, ART_GALERIE_REST, ART_GALERIE_SONST,
    ART_TOOL_KACHEL, ART_TOOL_DATEN, ART_TOOL_DATEN_WICHTIG, ART_DATEI, ART_PAKET_DATEI,
    ART_REST, ART_FAKE_LIZENZ, ART_APP_DATEN, ART_UNBEKANNT, ART_SPIEL_SICHERUNG,
    ART_JAILBREAK,
    ART_ALTE_SICHERUNG,        /* NEU 1.0.7 (PS5-Test 02.11.2026): Datenbank-Kopien älterer PS5-Cleanup-Versionen (ps5cleanup_db_…) */
    ART_USB_KOPIE,             /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53): eigene Daten, die die Konsole auf ein USB-Laufwerk kopiert hat (PS5/CREATE ...) */
    ART_PROTOKOLL,             /* NEU 1.0.8 (07.11.2026): Protokoll von PS5 Cleanup aus einem früheren Lauf (ps5cleanup_protokoll_…) */
    ART_STORE_FASSUNG          /* NEU 1.0.9 (#145): vorige Fassung einer App samt allem, was darin lag - von ProsperoStore aufgehoben */
};
enum { AMPEL_GRUEN = 0, AMPEL_GELB = 1, AMPEL_ROT = 2 };
/* NEU 1.0.6 (da_Chris86 28.10.2026): Speicherorte. USB = USB-Platte als erweiterter Speicher, USB-Stick = normaler Datenträger */
/* 1.9 (da_Chris86 20.12.2026 19:16): eindeutige Namen - ORT_ERW = erweiterter Speicher (USB-Festplatte, von der PS5 für Spiele formatiert,
 * /mnt/ext*), ORT_USB_LAUFWERK = USB-Laufwerk (exFAT/FAT, /mnt/usb*: ELF-Dateien, Protokolle, Sicherung). Vorher ORT_USB bzw. ORT_STICK. */
enum { ORT_INTERN = 0, ORT_M2 = 1, ORT_ERW = 2, ORT_USB_LAUFWERK = 3 };
int         kern_pfad_ort(const char *p);            /* Ort eines Pfads */
bool        kern_titel_gleich(const char *a, const char *b);   /* NEU 1.9 (Prüfung 716): zwei Spielnamen gleich (ohne ™ ® Groß/klein ...) */
const char *kern_ort_vorsatz(int ort);               /* "M.2 – " usw., intern "" */
const char *kern_ort_name(int ort);                  /* "M.2-SSD" usw. */
static inline bool ist_teil(const eintrag *f, const char *t) { return f->Teil != NULL && strcmp(f->Teil, t) == 0; }

/* class Groesse (Kern.cs) */
typedef struct { long long Bytes; int Dateien; int Ordner; bool Gekappt; bool Lesefehler; } groesse;

/* Selbstschutz der ELF-Version (NEU in 1.1, siehe kern_selbstschutz.c) */
typedef struct {
    bool   aktiv;              /* aus = Kern verhält sich exakt wie 1.0.5 */
    bool   unsicher;           /* eigener Ort nicht feststellbar -> alle Homebrew-Daten gesperrt */
    bool   eigen_gefunden;
    bool   launcher_gefunden;
    sliste pfade;              /* geschützte Pfade samt Inhalt; Ordner darüber werden nie als Ganzes gelöscht */
    const char *fehler;        /* NEU 1.1 (S3): Ermittlung scheiterte an einem Lesefehler -> Suche bricht ab */
    int    kopien;             /* NEU 1.1 (S2): gefundene Programmdateien mit unserer Kennung */
    sliste app_teile;          /* NEU 1.4 (PS5-Test 25.11.2026): Kachel unserer App - nur geschützt (entfernt sie nur der Hintergrundteil), in der Liste aber "PS5 Cleanup selbst" */
    sliste eigene;             /* NEU 28.10.2026: was zu PS5 Cleanup selbst gehört (Programmdateien, Daten, Kachel) - wird am Ende entfernt */
    bool   kachel_unklar;      /* NEU 1.6 (#899, Codex 612): eigene Kachel /user/app/PSCL00001 war nicht lesbar - nur geschützt, nie selbst entfernt */
    bool   frei;               /* NEU 28.10.2026: gerade läuft die Selbstentfernung - eigene Pfade sind dann nicht gesperrt */
    sliste unlesbar;           /* NEU 1.0.6 Fix (30.10.2026, Playden): Ordner, die die PS5 nicht lesen lässt (privat) - geschützt, still übersprungen */
    sliste diag;               /* NEU 1.0.8 (Arbeitsplan 2.5): nicht lesbar oder zu tief - in DIESER Suche gefunden (fürs Protokoll, je Suche neu) */
    sliste zu_tief;            /* NEU 1.0.8: davon die Ordner, die nur zu tief liegen (SUCH_TIEFE) - je Suche neu */
    sliste sys_datiert;        /* NEU 1.9 (da_Chris86 19.12.2026): Dateien unter /system_ex mit echtem Datum (Sony ab Werk: 01.01.1980) - nur Auskunft, je Suche neu */
    sliste lese_fehler, lese_code;   /* NEU 1.0.10 (Rückmeldung): nicht lesbare Ordner dieser Suche und der Grund (EACCES ...), gleicher Index - je Suche neu */
} selbstschutz;

/* NEU 1.4 (#119): Messung des Selbstschutz-Scans - nur lesen/zaehlen, aendert den Ablauf nicht.
 * Zeigt auf einer langsamen Konsole, WO die Zeit hingeht (welcher Ort, wie viele Dateien geoeffnet/ganz gelesen). */
typedef struct {
    double    ort_ms[7];     /* 0=/user/data 1=M.2 2=USB-Erw 3=download 4=temp 5=bgft 6=alle USB-Sticks zusammen */
    long      geoeffnet;     /* Dateien >= SELBST_MIN_BYTE, deren Kopf gelesen wurde (Magic-Pruefung) */
    long      elf_gelesen;   /* davon echte ELF, die ganz nach der Kennung durchsucht wurden */
    long long bytes_elf;     /* grob: Summe der Groessen dieser ELF-Dateien */
} schutz_mess;

#define RM_MAX 16 /* NEU 1.0.10: so viele verschiedene Fehler-Kürzel merkt sich die Rückmeldung */
typedef struct { char k[RM_MAX][32]; int n[RM_MAX]; int z; } rm_zaehler;   /* NEU 1.0.10: Kürzel mit Anzahl (kern_rm_zaehle) */
typedef struct kern {
    arena   *a;                         /* Speicher dieses Kerns */
    sitzung *S;                         /* die "Verbindung" (Zugriffsschicht + Sitzung) */
    void   (*melde)(void *ctx, const char *text);   /* Melde */
    void    *melde_ctx;
    void   (*warte)(void *ctx, int ms);             /* Warte */
    void    *warte_ctx;
    void   (*vor_anhalten)(void);                  /* NEU 1.8 (PS5-Test 13.12.2026): nur die PS5-App - schließt ein gewähltes Spiel / eine gewählte App, die gerade läuft, BEVOR ps4mount angehalten wird (ps4mount weigert sich, solange ein Spiel offen ist) */
    int    (*titel_zu)(const char *liste);         /* NEU 2.0 (28.12.2026): nur die PS5-App - schließt diese offenen Titel ("CUSA00003,PPSA01234"), Rückgabe: wie viele zu sind (Zurückholen) */
#define NACH_ANHALTEN_ENDE (-3)     /* NEU 2.1 (F-126): nicht löschen, der Grund ist schon gezeigt */
    int    (*nach_anhalten)(void);                 /* NEU 1.0.10 (da_Chris86 14.11.2026 11:00): nur die PS5-App setzt es - dann werden ShadowMount und ps4mount vor JEDEM Löschen angehalten und danach alle übrigen nachgeladenen Programme beendet; Rückgabe: wie viele beendet wurden */
    volatile bool abbruch;              /* Abbruch */
    volatile bool anhalten;             /* NEU 1.0.8 (Arbeitsplan 3.4): Löschen nach dem laufenden Eintrag anhalten - wirkt nur zwischen zwei Einträgen */


    /* Schutzliste */
    mtab LINK_CACHE;                    /* ordinal: Elternordner -> dliste* (NULL = gibt es nicht) */
    int  WAR_SCHON_WEG;

    /* Suche (Suche.cs) */
    pliste Funde;                       /* eintrag* */
    bool   m2Da;
    bool   M2_OHNE_USER;
    bool   USB_SPEICHER;
    int    M2_GERAET;                   /* NEU 27.10.2026 (Durchlauf 1 auf da_Chris86s PS5): M.2-Gerät /dev/ssd1 vorhanden? 1 ja, 0 nein, -1 unbekannt (/dev nicht lesbar) */
    bool   M2_UNKLAR;                   /* NEU 1.1: M.2 nicht (richtig) erkannt - seit 27.10.2026 21:39 nur noch für Texte, sperrt nichts */
    bool   FUNDE_GUELTIG;               /* statt FUNDE_IP: erst gültig, wenn die Suche ganz durch ist */
    bool   STICK_DA;                    /* NEU 1.0.6: mindestens ein normaler USB-Stick (/mnt/usbN) lesbar */
    bool   MERKE_STICK;                 /* NEU 1.0.6: gerade wird ein USB-Stick gelistet -> Einträge nur einzeln */
    sliste KOMPRIMIERUNG;
    sliste AUFGEKLAPPT;
    mtab   LEER_DANACH;                 /* ci: Gruppe -> sliste* */
    sliste SHARES;
    bool   MERKE_OK;
    pliste bau;                         /* eintrag* */
    mtab   TITEL_CACHE;                 /* ci: id -> titelinfo* */
    const char *APP_ROH;
    int    APP_ART;                     /* NEU 1.0.7: 0 unbekannt, 1 Spiel, 2 App (Sony: applicationCategoryType bzw. CATEGORY) */
    mtab   NAMEN_CACHE;                 /* ci: id -> const char* */
    mtab   NPWR_NAMEN;                  /* ci */
    mtab   NPWR_KACHEL;                 /* NEU 1.0.7: Trophaeen-Kennung -> Kennung der Kachel (fuer das Kachelbild in der Oberflaeche) */
    bool   NPWR_VOLL;                   /* Prüfung 776 P2-1: das Nachschauen hat NPWR_KACHEL und NPWR_ALLE ganz gefüllt (nicht mittendrin abgebrochen) */
    mtab   NPWR_NR;                     /* NEU 1.0.7 (PS5-Test 02.11.2026): Trophäen-Kennung -> "Nr" (1, 2 ...), nur wenn das Spiel mehrere Listen hat */
    const char *EIGENES_PROTOKOLL;      /* NEU 1.0.7 (02.11.2026, aus Plan 1.0.8 4a vorgezogen): Protokoll-Datei, in die PS5 Cleanup gerade schreibt
                                         * (USB-Stick) - wird nie angeboten, sonst ließe sie sich in einem zweiten Durchgang mitlöschen */
    const char *PROTOKOLL_JETZT;        /* NEU 03.11.2026: Protokoll-Datei dieses Laufs (USB-Laufwerk, intern oder M.2) - bleibt immer */
    sliste TEST_ORDNER;                 /* NEU 1.0.8 (Arbeitsplan 2.7, Codex-Prüfung 74): Ordner der Test-Fassung (Mitschnitt, Bilder) an allen möglichen
                                         * Orten - nie angeboten, nie gelöscht, auch kein Ordner darüber (kern_test_ordner). Leer in allen anderen Fassungen */
    bool   PROTOKOLLE_FREI;             /* NEU 03.11.2026: nur während kern_alte_protokolle_weg - alte Protokolle auf der Konsole löschbar */
    mtab   NPWR_GALERIE;                /* ci */
    mtab   GALERIE_NAMEN;               /* ci */
    /* NEU 1.0.7 (PS5-Test 02.11.2026): Namen und Zuordnung von Resten - nur aus Metadaten, nie aus ähnlichen Kennungen oder Namen */
    mtab   VERKNUEPFT;                  /* ci: Kennung -> installiertes Spiel, das sie als dasselbe Spiel nennt (Zusatzinhalt-Kennung; "" = widersprüchlich) */
    mtab   VERK_ANDERS;                 /* F-045: verknüpfte Kennung, deren eigene Daten einen ANDEREN Namen tragen (GTA VI nennt GTA V) - ein eigenes Spiel, eigene Kachel */
    mtab   VERK_SPST;                   /* ci: Kennung -> installiertes Spiel, dessen Spielstände darunter liegen (INSTALL_DIR_SAVEDATA; "" = widersprüchlich) */
    mtab   VERK_BELEG;                  /* ci: Kennung -> Beleg (z. B. "INSTALL_DIR_SAVEDATA von PPSA04264") */
    mtab   SPIEL_DA;                    /* NEU 1.6 (07.12.2026): ci: Kennungen, zu denen eine Spieldatei oder ein entpacktes Spiel gefunden wurde (spiel_zusatz); 1.8: Wert = sliste* ihrer Pfade */
    mtab   INSTALLIERT;                 /* ci: installierte Kennungen mit eigenen Angaben (während der Suche) */
    mtab   SID_KAPUTT;                  /* ci: Kennung -> Anzahl kaputter Zusatzinhalt-Angaben (SERVICE_ID_ADDCONT_ADD_n / serviceIdForSharing) */
    mtab   SID_GEZAEHLT;                /* "Kennung|Feld" schon als kaputt gezählt (param.sfo, param.json und appinfo.db nennen dieselben Felder) */
    sliste SID_WARNUNG;                 /* Warnzeilen für das Protokoll */
    mtab   REST_NAMEN;                  /* ci: Kennung -> Name aus verbliebenen Angaben (Begleitdatei der Aufnahmen, Spielstand) */
    /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86: Spielstand "CUSA09172 (Spiel/App unbekannt)" und zwei Trophäen-Listen ohne Namen, obwohl
     * L.A. Noire und Red Dead Redemption 2 vorher installiert waren). Weitere Belege für Namen - alle nur gelesen, PS5 Cleanup speichert
     * dafür nichts (da_Chris86 13:32: "keine Daten speichern auf der PS5, außer die Logs"): */
    mtab   PROT_NAMEN;                  /* ci: Kennung -> Name aus früheren Protokollen von PS5 Cleanup (Liste der PS4-Spiele, gelöschte Spiele) */
    mtab   PROT_NPWR;                   /* ci: NEU 1.0.8 - Trophäen-Kennung -> Name aus früheren Protokollen (gelöschte Trophäen-Listen und Fortschritte) */
    mtab   SPST_TITEL;                  /* ci: Kennung -> Titel der Spielstände laut Sonys Spielstand-Liste (savedata.db), "" = uneinheitlich */
    mtab   PKG_NAMEN;                   /* ci: Kennung -> Name aus dem Kopf einer gefundenen PKG-Datei (Spiel, Update, App - nie Zusatzinhalt) */
    mtab   PKG_TRP;                     /* Kopf der Trophäen-Datei im PKG (96 Byte als Hex) -> Name des Spiels */
    mtab   NAMEN_OFFEN;                 /* ci: Kennungen, die beim Anlegen der Einträge ohne Beleg "unbekannt" blieben (nicht bei Widerspruch) */
    mtab   NPWR_OFFEN;                  /* ci: Trophäen-Kennungen, die beim Anlegen "unbekannt" blieben */
    mtab   NPWR_PKG;                    /* ci: Trophäen-Kennung -> Name über dieselbe Trophäen-Datei in einer PKG-Datei (nach der Suche) */
    mtab   PKG_TRP_NR;                  /* ci: NEU 1.0.8 - Kopf der Trophäen-Datei (Hex) -> ihre Nummer im PKG (1, 2 ...), nur bei mehreren Listen */
    /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31, da_Chris86: "bei den PS4-Spielen sind die Bilder und die Beschriftung da, bei den PS5-Spielen
     * nicht"): PS5-Spiele ohne Kachel bekommen Name und Bild aus Sonys eigenen Angaben, die noch auf der Konsole liegen */
    mtab   NPWR_UCP;                    /* ci: Trophäen-Kennung -> Name aus der PS5-Trophäen-Liste selbst (TROPHY.UCP), "" = keiner */
    mtab   BILD_ORT;                    /* ci: Kennung -> "Pfad\nAnfang\nLänge" von icon0.png einer Spieldatei (.exfat) oder eines Spielordners
                                         *     ohne Kachel; Länge 0 = ganze Datei. Liest nur die Oberfläche (kachelbild_laden). NEU 1.0.9: auch aus
                                         *     einer PS4-PKG-Datei (icon0.png) */
    mtab   BILD_UPD;                    /* NEU 1.0.9: ci: Kennung -> (void *)1, wenn BILD_ORT aus einer Update-PKG stammt (die Spiel-PKG geht vor) */
    /* NEU 1.1 (da_Chris86 15.11.2026 10:58): Bilder für ELF-Dateien ohne eigenes Bild aus dem Katalog eines Payload-Verwalters (kern_suche.c elf_katalog_laden) */
    mtab   BILD_PROG;                   /* NEU 1.3: ci: Ordner unter /user/data -> sliste* der Programmdateien, die ihn als ihren eigenen nennen (kern_suche.c rezept_payloads) */
    mtab   ELF_BILD_VON;                /* Schlüssel (kern_elf_bildschluessel) -> Pfad der ELF-Datei, zu der das Bild in BILD_ORT gehört */
    mtab   ELF_KAT_SUM, ELF_KAT_NAME;   /* Prüfsumme (SHA-256, klein) bzw. Name ohne Version (kern_elf_katalog_schluessel) -> kat_wert (kern_suche.c) */
    int    ELF_KAT_STAND;               /* 0 = noch nicht gelesen, 1 = Katalog mit Bildern da, -1 = keiner */
    int    PRIVAT_ORTE;                 /* NEU 1.0.9: so viele private Orte von Programmen fand die letzte Suche (kern_privat.c) */
    void (*appinfo_lesen)(struct kern *k, void (*zeile)(struct kern *k, const char *titel, const char *feld, const char *wert));
                                        /* Plattform: Sonys appinfo.db NUR LESEN und jede Zeile INSTALL_DIR_SAVEDATA / SERVICE_ID_ADDCONT_ADD_n
                                         * melden (NULL = nicht verfügbar - dann nur param.sfo / param.json). NEU 1.0.8: dazu aus Sonys
                                         * Spielstand-Liste (savedata.db) je Spielstand eine Zeile mit dem Feld SPIELSTAND_TITEL (Wert = Titel).
                                         * Spielstände, deren Titel gleich ihrem Untertitel ist, meldet die Plattform nicht (L.A. Noire:
                                         * "Benutzereinstellungen & Freischaltobjekte" - das ist kein Spielname) */
    sliste SpielQuellen;
    bool   BD_DISC;             /* NEU 1.0.6 (da_Chris86 29.10.2026 19:12): Blu-ray-Jailbreak-Disc im Laufwerk (nur gelesen) */
    sliste JB_QUELLEN;          /* NEU 29.10.2026 (Codex-Prüfung 38): Spieldateien, auf die eine Kachel eines Jailbreak-Einstiegs zeigt */
    mtab   QuelleInfo;                  /* Quelle -> qinfo* (seit 27.10.2026 Groß/klein genau, Codex-Prüfung 14) */
    mtab   ORDNER_CACHE;                /* ci: Ordner -> sliste* */

    /* Größen (Ausfuehren.cs) */
    mtab   PFAD_GROESSE;                /* ordinal: Pfad -> groesse* (nur unter groessen_sperre, Speicher in ga) */
    arena *ga;                          /* eigener Speicher für PFAD_GROESSE (auch aus dem Hintergrund-Zählen) */
    void  *groessen_sperre;             /* pthread_mutex_t* */
    bool   GROESSE_GEKAPPT;
    void (*GroesseStand)(void *ctx, long long b, int n);   /* Zwischenstand beim Zählen vor dem Löschen */
    void  *groesse_ctx;

    /* Ausführen / ShadowMount */
    bool   SM_ANGEHALTEN;
    const void *SS_OHNE_EINTRAG;   /* NEU 1.7 (Testumgebung U3, 08.12.2026): Spielstand-Eintrag, für den Sony keinen Listeneintrag hatte (0 ausgetragen) */
    int    AUS_SPIELSTAND, AUS_KACHELDB;   /* NEU 1.1.1: in diesem Lauf ausgetragen (Spielstand-Gruppen, Kacheln aus Sonys Datenbank) - belegt keinen Platz, ist aber eine Änderung */
    bool   KOMPLETT_LAUF;               /* NEU 1.0.10 (da_Chris86 14.11.2026 12:18): der laufende Löschlauf ist die vollständige Bereinigung - am Ende startet die PS5 neu */
    bool   PROG_BEENDET;                /* NEU 1.0.10: in diesem Löschlauf wurden Programme im Hintergrund beendet (Hinweis am Ende) */
    bool   SM_STOP_GESENDET;
    const char *SM_GRUND;
    bool   SELBST_M2_BLEIBT;           /* NEU 2.1 (da_Chris86 2.1.2027 12:30, Prüfung 816 P2-1): "Alles bereinigen" ohne M.2 - der Hintergrundteil lässt auch die eigenen Protokolle dort stehen */
    bool   SM_SICHER_AUS;              /* NEU 1.4 (Rückmeldung #260, 27.11.2026): ShadowMount läuft sicher nicht (Programmliste), die Spiele hat ein anderes Programm eingebunden */
    void (*Fortschritt)(void *ctx, int nr, int anzahl, const eintrag *f);   /* nur Anzeige */
    void  *fortschritt_ctx;
    int    verbindung_nr;               /* wechselt bei kern_verbinden: Liste gilt nur für dieselbe "Verbindung" */
    int    PKG_GELISTET;                /* NEU 1.0.8 (Codex-Prüfung 83): Einträge, die die Suche nach PKG-Dateien in Ordnern gelistet hat (Grenze je Suche) */
    int    PKG_GEFUNDEN;                /* NEU 1.0.8 (Codex-Prüfung 96): PKG-Dateien, die sie in Ordnern gefunden und einzeln angelegt hat (Grenze je Suche) */
    int    funde_verbindung_nr;         /* statt FUNDE_IP */

    selbstschutz SCHUTZ;                /* NEU 1.1 */
    /* NEU 1.0.7 (da_Chris86 03.11.2026 19:44-19:46): freiwillige QR-Rückmeldung - die Fehler des letzten Löschlaufs als Kürzel
     * "schritt.art.ort.code" (z. B. "sony.ps4.i.0x80990001"). Nur Kürzel aus festen Listen und der reine Fehlercode - keine Namen,
     * keine Kennungen, keine Pfade. RM_ERFASSEN nur während des Löschens (ablauf.c). */
    bool   RM_ERFASSEN;
    pliste *GELOESCHT;                  /* NEU 1.0.10 (Codex-Prüfung 172): während kern_fuehre_loeschung - Einträge, die dieser Lauf wirklich gelöscht hat */
    char   RM_SCHRITT[12], RM_CODE[20];
    double MESS_REZ_MS; int MESS_REZ_DATEIEN; long long MESS_REZ_BYTES; int MESS_REZ_VOLL; char MESS_REZ_GRUND[240]; int MESS_REZ_GRUENDE;   /* NEU 1.9: erster Grund für "nicht alles lesbar" und wie oft */   /* NEU 1.5 (#812): Programme lesen - Dauer, Dateien, Bytes; 1 = Grenze erreicht, 2 = nicht alles lesbar (Codex 605) */
    int LAUFWERK_WEG;          /* NEU 1.9 (Ruhemodus-Test .102 21.12.2026): beim Größenzählen war ein USB-Laufwerk/erweiterter Speicher weg - 3 USB, 2 erweitert, 0 nein (__atomic) */
    const char *ZAEHLT_TEXT;   /* NEU 1.5 (PS5-Test 05.12.2026): Eintrag, den die Größenzählung im Hintergrund gerade zählt (NULL = keiner) - nur mit __atomic lesen/schreiben (Codex 607) */
    double ZAEHL_T0, ZAEHL_VOR, ZAEHL_MAX; char ZAEHL_WER[200];   /* NEU 2.1 (F-118): Größenzählen seit dem letzten Nachschauen - Beginn dieses Laufs (0 = keiner), Dauer früherer Läufe, der Eintrag mit der längsten Zeit (fürs Protokoll) */
    int SONY_WARTEN_S;                  /* NEU 1.1 (15.11.2026, wie ps5upload storage_cleanup.c: bis 5 Minuten): so lange auf Sonys Hintergrund-Löschen warten (kern_neu: 300; Tests kürzer) */
    bool SonyAbgelehnt;                 /* NEU 1.0.10 (Codex-Prüfung 171): letzter Sony-Auftrag wurde ausdrücklich abgelehnt (553), nichts angenommen */
    bool SonyLeerStehen;                /* NEU 1.8 (#1498, Prüfung 656): Sony hat die Kachel ausgetragen, der vorher leere Spielordner blieb stehen */
    const char *RM_HINWEIS;             /* Schritt, der gerade fragt ("sony", "med", "ss") - NULL = aus dem Text erkennen */
    char   RM_FEHLER[RM_MAX][48];      /* NEU 1.0.10: gleiche Fehler zusammengefasst (RM_ANZ = wie oft), bis 1.0.9 die ersten 5 */
    /* NEU 1.0.10 (da_Chris86 10.11.2026 18:15, Punkte 5 und 7): zu welchem Programm die Fehler gehören (Kürzel aus fester Liste, kern_rm_programm)
     * und was geklappt hat ("weg.art", z. B. "sony.ps5") - beide zusammengefasst mit Anzahl */
    rm_zaehler RM_PROG, RM_OK;
    int    RM_ANZ[RM_MAX];
    int    RM_FEHLER_N;
    volatile int SUCHE_SCHRITT, SUCHE_ORT;   /* NEU 1.1 (Entwurf "0 – Nachschauen"): Schritt der Suche (0..KERN_SUCHE_SCHRITTE) und welcher Speicher gerade (-1 = mehrere) - nur Anzeige */
    volatile long long SUCHE_LW_GES[4], SUCHE_LW_DA[4];   /* NEU 2.0 (27.12.2026): Schritt 10 - Byte der Programmdateien je Speicher (ORT_*), zu lesen und gelesen - nur Anzeige */
    int MESS_BELEG_GELESEN, MESS_BELEG_BEKANNT;   /* NEU 2.0 (28.12.2026): Programme der Kacheln - noch einmal gelesen / schon aus dem Rezept bekannt (belege.c) */
    char MESS_TEILE[700]; double MESS_TEIL_AB;   /* NEU 2.0 (28.12.2026): Teile der Schritte 9 und 11 über 200 ms, fürs Protokoll (suche/lauf.c teilzeit) */
    volatile int SUCHE_LW_MS[4];   /* NEU 2.0 (28.12.2026): nach wie vielen ms die Programmdateien dieses Speichers gelesen waren (gleichzeitig ab demselben Anfang) - nur Protokoll */
    volatile int SUCHE_TEIL;            /* NEU 1.1 (16.11.2026): wie weit die Sicherheitsprüfung (Schritt 0) ist, 0..KERN_SUCHE_TEILE - nur Anzeige */
    schutz_mess MESS119;                /* NEU 1.4 (#119): Messung des Selbstschutz-Scans (nur Anzeige/Protokoll) */
    volatile int FEHLER_ZAHL;           /* NEU 1.0.8 (Codex-Prüfung 76): fehlgeschlagene Einträge dieses Löschlaufs, ohne Grenze (Seite "Löschen läuft") */
    volatile long long FREI_BISHER;     /* NEU 1.0.8 (Codex-Prüfung 76): in diesem Lauf wirklich frei geräumt, vor dem laufenden Eintrag (Byte) */
    bool   simulation;                  /* NEU 1.1: Zugriff ist eine Simulation -> ShadowMount nie wirklich anhalten */
    bool   SONY;                        /* NEU 1.0.6: Sonys Deinstallations-Dienst ist da (PS5) - Kacheln gehen über Sony */
    bool   MEDIEN;                      /* NEU 1.0.7 (01.11.2026): Sonys Löschdienst für Bilder/Videos ist da (PS5) - Aufnahmen nur darüber */
    const char *MEDIEN_GRUND;           /* NEU 1.9 (Befund 14.12.2026): warum nicht (Antwort der Zugriffsschicht, z. B. "App offen lassen") - NULL = allgemeiner Satz */
    mtab   NPWR_ALLE;                   /* NEU 2.0 (Prüfung 768 P3-2): Trophäen-Liste -> alle installierten Spiele, die sie nennen ("CUSA00002,CUSA00003"); NPWR_KACHEL kennt nur das erste und
                                         * wird auch von der Oberfläche gelesen. Nur für "Spiel noch offen?" und die Listen-Regel beim Zurückholen */
    bool   TITEL_UNKLAR;                /* NEU 2.0 (Prüfung 768 P2-1): kern_titel_offen konnte die laufenden Programme nicht lesen */
    bool   PS4TR_GESPERRT;              /* NEU 2.0 (28.12.2026): Firmware über PS5C_FW_PS4TR oder nicht lesbar (ablauf_firmware) */
    bool   PS4TR_EINZELN;               /* NEU 1.9 (16.12.2026): PS4-Spiele lassen sich einzeln aus der Trophäen-Liste austragen (SITE PS4TR?) */
    int    AUS_PS4TR;                   /* NEU 1.9: in diesem Lauf aus der Trophäen-Liste ausgetragene PS4-Spiele */
    mtab   PS4TR_OFFEN;                 /* NEU 2.1 (Prüfung 807 P2-1): Konto -> was dieser Lauf aus Sonys Liste ausgetragen und noch nicht abgeglichen hat */
    bool   SPIELSTAENDE;                /* NEU 1.0.7 (01.11.2026): Sonys Spielstand-Liste kann ausgetragen werden (PS5) - Spielstände nur so */
    int    SYSEX; const char *SYSEX_GRUND;   /* NEU 1.0.7: /system_ex für leere Einhängeordner beschreibbar? 0 = noch nicht gefragt, 1 = ja, -1 = nein (Grund) */
    bool   SELBST_UEBERGEBEN;           /* NEU 1.0.6: Kachel + Startordner entfernt der Hintergrundteil nach dem Ende der Oberfläche */
    bool   SELBST_DIAG;                 /* NEU 1.0.6: während der Selbstentfernung jede Meldung auch ins Diagnoseprotokoll */
    sliste GEISTER;                     /* NEU 1.0.6: Namen der Kacheln, die nach dem Löschlauf im Menü stehen bleiben (Sony lehnte ab) */
    pliste PS4;                         /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): installierte PS4-Spiele (ps4_spiel*) - kern_ps4_erfassen */
    mtab   PS4_WEG;                     /* NEU 1.0.7: "Basis|CUSAxxxxx" der PS4-Spiele, die in diesem Lauf gewählt sind (dürfen weg) */
    bool   PS4_UNKLAR;                  /* NEU 1.0.7: Inventar ließ sich nicht erstellen -> jeder PS4-Pfad eines nicht gewählten Spiels bleibt */
    int    PS4_GESCHUETZT;              /* NEU 1.0.7: so viele Einträge hat der PS4-Schutz im letzten Lauf zurückgehalten */
    /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12-15:27): einzelne Playden-Spiele ganz entfernen, Playden und ps4mount vorher beenden */
    sliste PL_SPIELE, PL_SCHLUESSEL, PL_ORDNER;   /* je Suche: Kennung FAKE78xxx, Playdens Schlüssel (Steam-App-Nummer, "" = keiner), Spieldateien */
    sliste PL_DATEN;                              /* NEU 1.0.10 (Codex-Prüfung 169 (1)): dazu je Spiel der Ordner seiner Spielstände (data_root, "" = keiner) */
    bool   PS5TR_PAKET_BLEIBT;                    /* Prüfung 713 P2-1: "Alles bereinigen" mit bleibendem Spiel - PS5-Listen installierter Spiele bleiben */
    int    PL_BEHALTEN;                           /* Codex-Prüfung 163 (1): Speicher, die die vollständige Bereinigung behält (Bit 1<<ORT_*) - nie mitwählen */
    int    NOCHMAL_BEHALTEN;   /* NEU 2.1 (Prüfung 825 P1-1): gesetzt, solange eine Liste aus "Noch einmal versuchen" stammt - der nächste Versuch kennt den behaltenen Speicher noch */
    int    LAUF_BEHALTEN; bool LAUF_PAKET_BLEIBT; /* NEU 2.1: PL_BEHALTEN und PS5TR_PAKET_BLEIBT des letzten Löschlaufs - für "Noch einmal versuchen" (ablauf_nochmal_begrenzen) */
    mtab   PL_GESPERRT;                           /* NEU 1.0.10 (PS5-Test 12.11.2026 19:49): Löschlauf - Playden-Spiele, die sich nicht sicher austragen ließen (Kennung -> Grund): alles davon bleibt */
    int    PL_ZU; const char *PL_GRUND;           /* Löschlauf: 1 = Playden ist sicher zu, 0 = nicht sicher (Grund) - dann bleibt alles von Playden */
    int    P4M; const char *P4M_GRUND;            /* Löschlauf: 1 = ps4mount angehalten oder läuft nicht, 0 = läuft vielleicht noch (Grund) */
    sliste UNVERAENDERT;                /* NEU 1.0.7 (21:50): Einträge, die wegen unklarer Einbindung unverändert blieben (Text + Grund) */
    int    UNV_SM, UNV_FOLGE;            /* UNV_FOLGE: Backports, die bleiben, weil ihr Spiel bleibt */
    int    LETZT_FT;                    /* NEU 1.9 (Prüfung 678 P3-1): Fehler + Teilweise des letzten Löschlaufs */
    int    TEIL_SONY, UNV_ABH;          /* NEU 1.9 (#2409): Teilweise nur, weil Sony noch im Hintergrund löscht; Unverändert nur, weil ihr Spiel/ihre Kachel bleibt */
    int    UNV_SSO; bool SS_OFFEN;          /* NEU 1.9 (#2018): Spielstände blieben nur, weil ihr Spiel offen war (ANTW_SPIEL_OFFEN) */
    int    UNV_MED; bool MEDIEN_OHNE_APP;   /* NEU 1.9 (PS5-Test 15.12.2026): Aufnahmen blieben nur, weil die App nicht offen war (Antwort 409) */
    int    UNV_ANDERS; bool ANDERS;      /* NEU 2.1 (E-0101-02): bewusst in Ruhe gelassen, weil Sonys Datenbank oder Datei anders ist, als die PS5 sie anlegt (ANTW_ANDERS) */
    int    UNV_ANGEN;                    /* NEU 2.1 (Prüfung 814 P3-2): blieb, aber Sony hat den Auftrag vielleicht schon angenommen */
    int    UNV_STILL;                    /* NEU 2.1 (F-125): blieb, weil Sonys Dienst nicht geantwortet hat (g-still) */
    int    UNV_P4M; bool P4M_SELBST;     /* NEU 1.8 (#1637, PS5-Test 12.12.2026): unverändert, weil ps4mount sich nur wegen der laufenden App weigert */
                      /* NEU 1.8 (#1468): davon nur, weil ShadowMount nicht sicher angehalten war / eingebunden sein könnte */
    /* NEU 1.0.10 (da_Chris86 10.11.2026): Datenbank-Übersicht - Sonys Titel-Liste (app.db) gegen das, was auf der Konsole liegt (kern_appdb.c) */
    mtab   APPDB;                       /* ci: Kennung -> Angaben aus app.db ("u=..;l=..;t=..;h=..;x=..;g=..;c=..;s=..;n=Name"), je Suche neu (s: NEU 2.0) */
    mtab   BIBLIOTHEK;                  /* NEU 2.1 (F-081): Kennung -> "i=<1 installiert, 0 nur Bibliothek, ?>;n=<Name>" aus tbl_iconinfo aller Konten - je Suche neu */
    mtab   APPDB_KACHEL;                /* NEU 1.0.10: Kennungen der Einordnung 'k' (Kachel ohne Dateien, kern_appdb.c) - je Suche neu */
    mtab   AUFNAHMEN;                   /* NEU 2.0 (B5/B10): "/user/av_contents/..." -> "d=..;s=..;k=..;t=.." aus av_content.db - je Suche neu */
    mtab   AUFN_BILD;                   /* NEU 2.0 (B5/B10): Kennung "AUF..." -> Pfad des Vorschaubilds einer Aufnahme - je Suche neu */
    bool   JB_ELNINO;                   /* NEU 2.0 (Punkt 9 c): Kachel "ElNino Autoloader" gefunden - je Suche neu */
    mtab   STORE_KONZEPT;               /* NEU 2.0: conceptId -> Kennung (Store-Bildercache conceptmeta/<conceptId>, aus /user/appmeta/<Kennung>/param.json) - je Suche neu */
    sliste APPDB_ZEILEN;                /* Protokoll: Kopfzeile mit Zählern, dann je nicht installiertem Titel eine Zeile */
    char   APPDB_RM[48];                /* Rückmeldung: "i12.p1.x0.w0.v3.u0" (installiert, Platzhalter, Laufwerk fehlt, widersprüchlich, ohne Installation, unklar) */
    /* NEU 1.6 (kern_abgleich.c): Abgleich vor/nach dem Löschen - Ordner der Programm-/Spielbereiche und Sonys Titel-Liste */
    bool   AB_OK, AB_TITEL_OK;
    mtab   AB_EINZELN;                  /* NEU 2.1 (D2): gewählte Pfade unterhalb der verglichenen Ordner -> Ordner darüber */
    mtab   AB_NURWAHL;                  /* NEU 2.1 (Prüfung 798): Laufwerke (/mnt/usb0), auf denen vor dem Löschen nur Gewähltes lag */
    mtab   AB_ORDNER, AB_TITEL, AB_KINDER;
    bool   APPDB_FEHLER;                /* NEU 1.6 (Codex 611): die Plattform konnte app.db nur teilweise lesen (plattform_appinfo_lesen) */
    int    AB_WURZELN, AB_UNERWARTET;

    /* Konsole (Kern.cs): Modell und Laufwerks-Kopplung - nur gelesen */
    const char *MODELL_TYP;             /* "fat" / "slim" / "pro" / "" */
    bool   MODELL_DIGITAL;
    const char *MODELL_NR;              /* NEU 1.5: Modellnummer wie gelesen ("CFI-7021 B01Y"), für den genauen Namen; NULL = unbekannt */
    const char *HG_LISTE;               /* NEU 1.5 (da_Chris86 01.12.2026): nachgeladene Programme beim Nachschauen ("kstuff, elfldr") fürs Protokoll; "" = keine, NULL = nicht gelesen */
    bool   DDD_BEKANNT;                 /* DDD_STATUS != null */
    int    DDD_STATUS;
    /* NEU 1.2 (RAM bei wiederholtem Nachschauen): eigener Speicher je Nachschauen (kern_suche_funde). Frei wird er beim nächsten
     * Nachschauen - außer dem Speicher der Suche, aus der die gültige Liste (Funde) stammt. */
    arena *SUCH_A[4];                   /* Speicher der letzten Suchen */
    int    SUCH_N;
    arena *FUNDE_A;                     /* Speicher der Suche, aus der Funde stammt; frühere: kern_alte_suchen_frei */
    int    FUNDE_NR;                    /* zählt jedes Nachschauen und jedes Leeren von Funde - die Oberfläche baut ihre Listen dann neu */
    void  *ELF_MERK;                    /* NEU 1.2 (Leistung): Bild/Prüfsumme je Programmdatei (Pfad + Größe) über die Suchen hinweg - kern_suche.c */
} kern;

/* class Ergebnis (Ausfuehren.cs) */
typedef struct { bool Abgebrochen; int Fehler; bool SmGestoppt; groesse Frei; const char *SmText; bool Verloren;
                 int Teilweise;   /* NEU 1.0.6: Dateien gelöscht, aber die Kachel bleibt im Menü (Sony lehnte ab) - gilt nicht als ganz entfernt */
                 int Geschuetzt;  /* NEU 1.0.7: vom PS4-Schutz zurückgehalten (kein Fehler) */
                 int Unveraendert;  /* NEU 1.0.7 (21:50): wegen unklarer Einbindung unverändert gelassen (kein Fehler) */
                 bool Spaet;      /* NEU 2.1 (Prüfung 815 P3): abgebrochen, nachdem schon Programme geschlossen wurden */
                 bool Angehalten; int Rest;   /* NEU 1.0.8 (Arbeitsplan 3.4): auf Wunsch angehalten - so viele Einträge blieben unverändert */
               } ergebnis;
typedef enum { SM_ANGEHALTEN_Z, SM_LAEUFT_NICHT, SM_UNBEKANNT } smzustand;   /* SmZustand */

kern *kern_neu(zugriff *z);
void  kern_frei(kern *k);
void  kern_melde(kern *k, const char *text);

/* ---- NEU 1.0.7 (da_Chris86 31.10.2026 19:56): Schutz installierter PS4-Spiele (kern_ps4.c) ----
 * Hintergrund (31.10.2026, PS5 Pro FW 12.00): Sonys "Datenbank neu aufbauen" hat installierte PS4-FPKG-Spiele auf der internen SSD
 * gelöscht (app.pkg/patch.pkg weg, Ordner leer). Belegt auch in elf-arsenal (README) und ps5-db-backup (README): intern gelöscht,
 * M.2 bleibt, USB-Speicher nur, wenn abgesteckt. PS5 Cleanup darf solche Spiele nie unbeabsichtigt verlieren lassen. */
typedef struct {
    const char *id, *name, *basis;      /* basis: "/user", "/mnt/ext1/user" (M.2), "/mnt/ext0/user" (USB-Speicher) */
    int ort;                            /* ORT_INTERN / ORT_M2 / ORT_ERW */
    bool unklar;                        /* Ordner nicht lesbar, oder kein app.pkg aber andere Dateien -> gilt als installiert (geschützt) */
    bool app_da; long long app_bytes;   /* installierte app.pkg (> 0 Byte) */
    bool patch_da; long long patch_bytes; const char *version;
    int dlc;                            /* Zusatzinhalte (Ordner unter addcont/<ID>) */
    sliste lizenzen;                    /* Dateinamen in /user/license mit dieser Kennung */
    bool fake;                          /* mindestens eine Lizenz "fake..." */
    int konto_lizenzen;                 /* NEU 2.0 (Punkt 9 g): Lizenzdateien mit dieser Kennung in /user/home/<Konto>/license (nur Anzeige, Schutz bleibt wie bisher) */
    int eingetragen;                    /* im PS5-Menü eingetragen: 1 ja, 0 nein, -1 unbekannt (nur die echte PS5-Fassung fragt Sony) */
    bool app_link;                      /* NEU 2.1 (F-133): app.pkg ist eine Verknüpfung (PS4Mount zeigt damit auf die PKG-Datei) */
    bool p4m;                           /* NEU 1.4 (#120): ps4mount hat dieses Spiel eingebunden (Datei /user/data/ps4mount/CUSAxxxxx.src o.ä.) - leerer App-Ordner heißt dann "nicht eingehängt", nicht "Daten fehlen" */
} ps4_spiel;
void        kern_ps4_erfassen(kern *k);               /* nur lesen: k->PS4 neu aufbauen */
bool        kern_ps4_ueber_mount(const ps4_spiel *s);  /* NEU 2.1 (F-133): von PS4Mount eingehängt, nicht installiert */
bool        kern_ps4_installiert(const ps4_spiel *s); /* app.pkg da oder unklar */
const char *kern_ps4_zuordnung(arena *a, const char *p, const char **basis);   /* Kennung, zu deren Installation p gehört (NULL = keine); *basis NULL = mehrdeutig */
void        kern_ps4_weg_setzen(kern *k);             /* PS4_WEG aus der Auswahl (gewählte Einträge "Spiel") */
bool        kern_ps4_geschuetzt(kern *k, const char *p, const char **grund);   /* true = p gehört zu einem installierten, NICHT gewählten PS4-Spiel */
const char *kern_ps4_ort_text(int ort);
const char *kern_ps4_zeile(arena *a, const ps4_spiel *s);   /* "Name (CUSAxxxxx) – intern – 79,4 GB – Update 1.32 – Fake-Lizenz" */
const char *kern_abbild_titel_test(kern *k, const char *p, size_t *gelesen);   /* NEU 1.0.8: nur für die PC-Tests (Spiel-Abbild, kern_suche.c) */
const unsigned char *kern_ufs_datei_test(kern *k, const char *p, const char *innen, size_t *n);   /* NEU 1.0.9: nur für die PC-Tests (UFS2-Leser) */
/* NEU 1.0.9 (#144, kern_entpacken.c): zlib entpacken und gepackte Dateien in PFS-Abbildern (.ffpfsc, PFSC-Behälter) stückweise lesen - nur lesen */
long kern_entpacken(const unsigned char *ein, size_t en, unsigned char *aus, size_t amax, bool zlib_rahmen);   /* -1 = kaputt */
typedef struct {
    bool (*lies)(void *c, unsigned long long ab, size_t n, unsigned char *ziel); void *c;
    unsigned long long ab, gr;                     /* Behälter in der Datei: Anfang, gespeicherte Länge */
    unsigned long long tab, daten, laenge, bloecke;  /* Tabelle, Daten (ab Behälteranfang), ungepackte Länge, Zahl der 64-KB-Blöcke */
    long long im_puffer; unsigned char *puffer, *roh;
} kern_pfsc;
bool kern_pfsc_auf(kern_pfsc *p, arena *a, bool (*lies)(void *c, unsigned long long ab, size_t n, unsigned char *ziel), void *c,
                   unsigned long long ab, unsigned long long gr);
bool kern_pfsc_lies(kern_pfsc *p, unsigned long long ab, size_t n, unsigned char *ziel);
unsigned char *kern_pfsc_datei_stueck(const char *datei, unsigned long long cab, unsigned long long cgr, unsigned long long ab, size_t n);   /* Oberfläche: malloc, NULL = nicht lesbar */
const unsigned char *kern_pfs_datei_test(kern *k, const char *p, const char *innen, size_t *n);   /* nur für die PC-Tests (PFS-Leser) */
/* NEU 1.0.9 (Codex-Prüfung 130): BILD_ORT zerlegen - "Pfad\nAnfang\nLänge", gepackt (.ffpfsc) mit der Zeile "pfsc <Anfang> <Länge>" des
 * Behälters; NEU #149: in Stücken mit der Zeile "teile <n> <Anfang> <Länge> ..." (2 bis KERN_BILD_TEILE Stücke im Abbild, das erste bei
 * Anfang, zusammen Länge). Für die Oberfläche (app.c spiel_bild), im Test geprüft. false = nicht genau in dieser Form */
#define KERN_BILD_TEILE 64
/* NEU 1.1 (15.11.2026): vierte Zeile "b64 <SHA-256>" - an der Stelle steht das Bild als base64-Text (Katalog eines Payload-Verwalters,
 * JSON), dazu die Prüfsumme dieses Textes (64 Zeichen 0-9a-f; Codex-Prüfung 335: die Oberfläche prüft sie beim Laden - hat sich der
 * Katalog seit der Suche geändert, kein Bild). Länge 12 bis KERN_B64_MAX und durch 4 teilbar, sonst nichts dahinter. */
#define KERN_B64_MAX (4u * 1024 * 1024)
typedef struct { char pfad[1000]; unsigned long long ab, len, cab, cgr; bool gepackt, b64; char b64sum[65]; int teile_n; unsigned long long teile[KERN_BILD_TEILE][2]; } kern_bild_ort;
bool kern_bild_ort_lesen(const char *o, kern_bild_ort *b);
unsigned char *kern_bild_b64(const unsigned char *t, size_t n, size_t *m);   /* NEU 1.1: base64 streng entschlüsseln (malloc, *m Bytes); NULL = kein gültiges base64 */
unsigned char *kern_bild_lesen(const char *datei, const kern_bild_ort *b);   /* NEU #149: das Bild nach b aus datei (am Stück, gepackt, in Stücken); malloc, NULL = nicht lesbar */
const char *kern_pkg_zusatz_test(kern *k, const char *p, size_t *gelesen);   /* NEU 1.0.8: nur für die PC-Tests (PKG-Prüfung, kern_suche.c) */
const char *kern_rest_text(kern *k, arena *a);              /* NEU 1.0.7: was im Menü bleibt, dazu die Bitte ums Protokoll ("" = nichts) */
extern int (*kern_ps4_sony_eingetragen)(const char *id);
/* NEU 2.0 (Arbeitsplan Punkt 9 d, da_Chris86 25.12.2026 "Namen nur am Bildschirm"): Name eines Kontos (Ordner /user/home/<Konto>) für die Anzeige -
 * NIE ins Protokoll (geht mit jeder Rückmeldung hoch). NULL/"" = unbekannt. Gesetzt von der Plattform (plattform_ps5.c), sonst NULL */
extern const char *(*kern_konto_name)(const char *konto);
const char *kern_zeile_anzeige(arena *a, const eintrag *f);
const char *kern_text_konto(arena *a, const char *text, const char *schluessel);   /* NEU 2.0 (B8): " – Konto N" -> Name (nur Anzeige) */   /* kern_zeile, " – Konto N" durch den Namen ersetzt (nur für die Anzeige) */
/* NEU 1.0.10 (kern_appdb.c): Datenbank-Übersicht, nur lesen */
char kern_appdb_einordnen(arena *a, const char *id, const char *wert, int sony, bool installiert, bool ext_da, const char **text);   /* s p i x w v u */
void kern_appdb_uebersicht(kern *k);   /* nach der Suche: APPDB_ZEILEN und APPDB_RM aus APPDB */
/* NEU 1.6 (kern_abgleich.c): "sonst nichts verändert" - Fingerabdruck vor dem ersten Löschen, Vergleich am Ende, Ergebnis ins Protokoll. Nur lesen. */
typedef struct { int erwartet, unerwartet, neu, nicht_pruefbar; sliste zeilen, neu_zeilen; } kern_abgleich_ergebnis;
kern_abgleich_ergebnis kern_abgleich_vergleich(arena *a, const mtab *ordner_vorher, const mtab *ordner_nachher, const mtab *bereiche_lesbar_nachher,
                                               const mtab *kinder_vorher, const mtab *titel_vorher, const mtab *titel_nachher, bool titel_ok, const pliste *gewaehlt);
void kern_abgleich_vorher(kern *k, const pliste *gewaehlt);
void kern_abgleich_nachher(kern *k, const pliste *gewaehlt, bool verbindung_verloren);
/* NEU 1.3 (da_Chris86 21.11.2026, DRIVECLUB-Test, Meldung #87, Issue #5): Name eines Titels aus Sonys Titel-Liste (app.db, "n=" in APPDB) -
 * wenn sonst keiner da ist. "" = keiner oder unbrauchbar (leer, zu lang, Steuerzeichen) */
const char *kern_appdb_name(kern *k, const char *id);
/* NEU 2.1 (F-081, Namen): Sonys Bibliothek - was die Konten kennen, auch gekauft und längst deinstalliert */
const char *kern_bibliothek_name(kern *k, const char *id);   /* "" = keiner */
int kern_bibliothek_stand(kern *k, const char *id);          /* 1 = Sony führt ihn als installiert, 0 = nur Bibliothek, -1 = nicht darin oder unbekannt */
bool kern_appdb_installation_laeuft(kern *k, const char *id);   /* NEU 2.0: app.db contentStatus nicht 0 - Sony installiert/lädt gerade (Daten nie als Reste) */
bool kern_titel_homebrew(const char *id);   /* NEU 2.1: bekanntes Homebrew (Katalog) - lässt sich neu herunterladen */
const char *kern_titel_liste(arena *a, const char *id);   /* NEU 1.8: Name aus der Namensliste ("" = keiner) - kern_titel.c */
int kern_titel_online_setzen(const char *t, size_t len);   /* NEU 1.8: Homebrew-Namen vom Rückmelde-Server (GET /namen), einmal je Lauf */
/* app.db/appinfo.db nur lesen und prüfen: db/db_lesen.c (die Sicherung vom 31.10.2026 ist seit 1.0.8 ausgebaut) */

/* ---- NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 4): Geisterkacheln - Sonderbehandlung nur für belegte Fälle (kern_geister.c) ----
 * GEIST_NORMAL:       /system_ex/app/<ID> ist keine Einbindung -> wie 1.0.6: ein Sony-Auftrag, Ergebnis prüfen (so lief der echte Test
 *                     auf FW 12.00 am 31.10.2026 sauber, auch für ShadowMount+-Kacheln nach dem Anhalten von ShadowMount+).
 * GEIST_PS5UPLOAD:    PSUP00001 mit der nullfs-Einbindung von ps5upload (/data/ps5upload/tile/PSUP00001) -> Einbindung lösen,
 *                     Sony-Auftrag, prüfen, höchstens zwei weitere Versuche (Vorgehen aus ps5upload register.c unregister_title).
 * GEIST_EIGENES_SPIEL: NEU 1.0.7 (da_Chris86 01.11.2026 23:19, PS5-Test 23:13): nullfs-Einbindung genau des Spielordners, den die Kachel
 *                     selbst nennt (/user/app/<ID>/mount.lnk bzw. mount_img.lnk) - so hängt kstuff Ordner-Spiele auf der M.2 ein, sobald
 *                     ShadowMount+ angehalten ist -> Einbindung lösen (nur die Ansicht, der Spielordner bleibt), ein Sony-Auftrag, prüfen.
 * GEIST_UNVERAENDERT: jede andere Einbindung (ShadowMount+, kstuff, unbekannt) oder Zustand nicht feststellbar -> der ganze Eintrag
 *                     bleibt unverändert (keine Deinstallation, keine Datei gelöscht). */
enum { GEIST_NORMAL = 0, GEIST_PS5UPLOAD = 1, GEIST_UNVERAENDERT = 2, GEIST_EIGENES_SPIEL = 3, GEIST_HINTERLASSEN = 4 };
/* NEU 1.0.10 (da_Chris86 14.11.2026 14:28, PS5-Test 14:07 Kraken Mount/Spider-Man 2): GEIST_HINTERLASSEN - die nullfs-Einbindung eines
 * Hilfsprogramms, das in diesem Löschlauf schon beendet ist (alle nachgeladenen Programme sauber beendet, kern_geist_hinterlassen(true)):
 * sie gehört keinem laufenden Programm mehr -> Einbindung lösen (nur die Ansicht /system_ex/app/<ID>), ein Sony-Auftrag. Universell,
 * ohne Programmnamen. Quellen unter /mnt/shadowmnt (ShadowMount) bleiben wie bisher unverändert. */
void kern_geist_hinterlassen(bool an);
/* eingehaengt: 1 = /system_ex/app/<ID> ist ein eigener Einhängepunkt, 0 = nein, -1 = nicht feststellbar;
 * eigene_quelle: Spielordner, den die Kachel selbst nennt (mount.lnk / mount_img.lnk), oder NULL */
int kern_geist_regel(const char *id, int eingehaengt, const char *fstyp, const char *quelle, const char *eigene_quelle, const char **grund);

/* ---- Schutzliste (Kern.cs) ---- */
bool kern_erlaubt(kern *k, const char *p);           /* Erlaubt */
bool kern_test_ordner(const kern *k, const char *p);  /* NEU 1.0.8: p ist ein Ordner der Test-Fassung, liegt darin oder enthält ihn */
bool kern_laufende_aufnahme(const char *p);
bool kern_nexhen_symbol(const char *p);              /* NEU 1.9: genau die 7 Symbole der nexHEN-Toolbox unter /system_ex */
bool kern_nie_anfassen(const char *p);                /* NEU 1.1 (S5): Systembereiche, Konten, Lizenzen, Sony-Apps */           /* NEU 1.1 (U16): sharevideo_…_hdr.webm der PS5 */
bool kern_ohne_verknuepfung(kern *k, const char *p); /* OhneVerknuepfung */

/* ---- Suche (Suche.cs) ---- */
#define KAT_ANZ 7                                     /* NEU 1.0.7 (da_Chris86 31.10.2026): 7 Bereiche - Nummern intern fest:
                                                       * 1 Spiele, 2 Spielstände, 3 Trophäen, 4 Bilder & Videos, 5 Sonstiges, 6 Apps, 7 Jailbreak;
                                                       * angezeigt in der Reihenfolge ALLE_KAT (Spiele, Apps, Spielstände, ..., Jailbreak) */
const int *kern_alle_kat(void);                       /* NEU 1.0.7: Anzeige-Reihenfolge der Bereiche */
#define ALLE_KAT (kern_alle_kat())
const char *kern_kat_name(int k);                    /* KatName[k] */
const char *kern_spiel_marke_rx(arena *a);            /* NEU 1.7: Regex für das Wort in "  [Spiel: " (Spiel|game|übersetzt) */
const char *kern_kat_info(int k);                    /* KatInfo[k] */
const char *kern_json_titel(arena *a, const char *t);/* JsonTitel */
const char *kern_json_titel_sauber(arena *a, const char *t);   /* ohne den rohen Treffer (PKG-Dateien) */
mtab        kern_sfo_lesen(arena *a, const unsigned char *b, size_t n);   /* SfoLesen: ci-Tabelle -> sfowert* */
const char *kern_sfo_titel(arena *a, const mtab *h); /* SfoTitel */
const char *kern_sfo_titel_feld(int i);   /* F-066: i-ter Schlüssel des Titels in der gewählten Sprache, NULL = Ende */
const char *kern_sfo_wert(arena *a, const mtab *h, const char *schluessel);   /* NEU 1.0.7: Wert als Text ("" = fehlt) */
void        kern_abhaengige_mitnehmen(kern *k);      /* AbhaengigeMitnehmen */
bool        kern_pl_importiert(kern *k, const eintrag *f);   /* NEU 2.1 (F-135): Teil eines selbst importierten Playden-Spiels */
bool        kern_pl_eigener_ordner(const eintrag *f);   /* NEU 2.1 (Prüfung 817 P2-2): Ordner im Importordner, aus dem Playden ein importiertes Spiel spielt */
const char *kern_speicher_hinweis(kern *k);          /* SpeicherHinweis */
void        kern_elf_merk_frei(kern *k);             /* NEU 1.2: gemerkte Bilder/Prüfsummen der Programmdateien vergessen */
void        kern_suche_funde(kern *k);               /* SucheFunde - wirft bei Fehlern wie 1.0.5 */
/* NEU 2.1 (F-109, Meldung #3792: zweites Nachschauen 134 statt 66 MB): Speicher früherer Suchen frei geben. Nur aus der Hauptschleife, wenn nichts läuft und die neue Liste
 * schon einige Zeit angezeigt wird - bis dahin kann die Oberfläche noch auf die alte zeigen. Gibt zurück, ob etwas frei wurde. */
bool kern_alte_suchen_frei(kern *k);
void        kern_abbruch_verbinden(kern *k);         /* NEU 1.4: K->abbruch gilt ab sofort (auch im Selbstschutz) */
const char *kern_gesperrt_text(void);                /* GESPERRT_TEXT */
const char *kern_nur_einzeln_text(void);
bool        kern_jb_einstieg(const char *id);   /* NEU 1.0.6/1.1 */
const char *kern_jb_hinweis(arena *a, const eintrag *f);   /* NEU 1.1; 1.0.6 mit dem Namen des Jailbreaks */
const char *kern_jb_warnung(arena *a, const eintrag *f);   /* NEU 1.0.6 (da_Chris86 29.10.2026): Warnung beim Anwählen */
const char *kern_jb_weg(const char *pfad);                 /* NEU 1.0.6: "Y2JB (YouTube)", "Lua-Jailbreak" ... oder NULL */
const char *kern_jb_weg_eintrag(const eintrag *f);         /* NEU 1.0.6 */
bool        kern_jb_abbild(const char *pfad);              /* NEU 1.0.6 (Codex-Prüfung 37): Spiel-Abbild eines Jailbreak-Einstiegs (Kennung im Namen) */
/* NEU 1.0.6 (da_Chris86 28.10.2026 23:16): eingerichteter Jailbreak-Einstieg laut letzter Suche ("Y2JB (YouTube)" ...), NULL = keiner.
 * *warnung: welche Einträge man nicht löschen darf, wenn man ihn behalten will. Speicher aus a. */
const char *kern_jailbreak_erkannt(kern *k, arena *a, const char **warnung);
const char *kern_jailbreak_kuerzel(kern *k, arena *a);   /* NEU 1.0.7: "y2jb,netflix,..." für die QR-Rückmeldung (keine Namen) */
void kern_rm_zeile(kern *k, const char *t);              /* NEU 1.0.7: Fehlercode und Schritt aus einer Protokollzeile merken (QR-Rückmeldung) */
void kern_rm_fehler_dazu(kern *k, const char *schritt, const char *art);   /* NEU 1.0.7: Fehler außerhalb eines Eintrags (Selbstentfernung) */
const char *kern_fehler_kurz(const char *t);                 /* NEU 1.0.10: Systemmeldung -> Kürzel (EACCES ...), NULL = keins */
int  kern_rm_unlesbar(kern *k, char *aus, size_t n);
void kern_rm_zaehle(rm_zaehler *z, const char *k);                 /* NEU 1.0.10: Kürzel zählen (neu oder +1), höchstens RM_MAX verschiedene */
int  kern_rm_zaehler_text(const rm_zaehler *z, char *aus, size_t n);   /* NEU 1.0.10: "k*n~k*n", häufigste zuerst */
const char *kern_rm_programm(kern *k, const eintrag *f);            /* NEU 1.0.10: Programm eines Eintrags als Kürzel (playden, pstore, sm ... hb, spiel, sonst) */
const char *kern_lese_grund(kern *k, const char *p);        /* NEU 1.0.10: Grund eines nicht lesbaren Ordners der letzten Suche (EACCES ...), NULL = unbekannt */        /* NEU 1.0.10: nicht lesbare Ordner der letzten Suche als "bereich.grund*anzahl~..." (ohne Pfade) */
const char *kern_app_daten(kern *k, const char *id);   /* NEU 1.1: /user/download/<ID>, wenn er mit der App gehen darf, sonst NULL */

/* ---- Auswahl (Ausfuehren.cs) ---- */
int   kern_anzahl(kern *k, int kat);                 /* Anzahl */
int   kern_anzahl_komplett(kern *k, int kat);        /* AnzahlKomplett */
pliste kern_gewaehlt(kern *k);                       /* Gewaehlt */
void  kern_sm_zuruecksetzen(kern *k);                /* SmZuruecksetzen */
void  kern_waehle_komplett(kern *k, bool m2, bool usb);  /* WaehleKomplett - NEU 1.0.6: M.2 und USB je auf Nachfrage */
bool  kern_komplett_dabei(kern *k, const eintrag *f, bool m2, bool usb);
bool  kern_bp_gehoert(kern *k, const eintrag *s, const char *id);   /* NEU 2.1: hält dieser Eintrag das Spiel mit dieser Kennung (Kachel, Ordner oder Spieldatei)? */
bool  kern_bp_spiel_weg(kern *k, const eintrag *f, bool komplett, bool m2, bool usb);   /* NEU 1.8: geht das Spiel dieses Backports ganz weg? */
void  kern_bp_zuruck(kern *k);                                                            /* NEU 1.8: freigegebene Backports wieder sperren */
void  kern_bp_freigeben(kern *k);                                                         /* NEU 1.8: Backports freigeben, deren Spiel mitgeht */
bool  kern_bp_spiel_noch_da(kern *k, const eintrag *f);                                   /* NEU 1.8 (Prüfung 654 B4): vor dem Löschen nachsehen */
void  kern_ps4tr_zuruck(kern *k);                                                         /* NEU 1.9: freigegebene PS4-Trophäen-Listen wieder sperren */
void  kern_ps4tr_mitnehmen(kern *k);                                                      /* NEU 1.9: PS4-Trophäen eines Kontos zusammen wählen, Listen freigeben */
bool  kern_ps4tr_fortschritt_da(kern *k, const eintrag *f);                               /* NEU 1.9: vor dem Löschen einer freigegebenen Liste nachsehen */
bool  kern_ps4tr_liste_komplett(kern *k, const eintrag *f, bool m2, bool usb);             /* NEU 1.9: geht die Liste mit den PS4-Trophäen ihrer Konten mit? */
bool  kern_ps4tr_rest(kern *k, const char *konto);                                        /* NEU 1.9 (Prüfung 682): Teil der PS4-Trophäen des Kontos noch da? */
bool  kern_ps4tr_buendel(kern *k, const char *konto);                                     /* NEU 1.9: gehen die PS4-Trophäen des Kontos gerade ganz (Gesamtzähler gewählt)? */
/* NEU 1.9 (kern_ps4tr.c): Aufbau der PS4-Trophäen-Dateien */
int   kern_trpuser_austragen(unsigned char *d, size_t n, const char *npwr, int abzug[4], size_t *neu_n, const char **grund);   /* 1 = ausgetragen (abzug: seine Trophäen je Stufe laut Liste), 0 = nicht drin, -1 = nein, die Liste ist anders als bekannt (grund) */
int  kern_trpuser_eintragen(unsigned char *d, size_t n, size_t platz, const unsigned char *eintrag, size_t eintrag_n, int zuschlag[4], size_t *neu_n, const char **grund);   /* NEU 1.9: Sichern & Wiederherstellen */
int  kern_trpuser_eintrag(const unsigned char *d, size_t n, const char *npwr, unsigned char *aus, size_t aus_n, const char **grund);   /* NEU 1.9 */
int  kern_trpuser_anzahl(const unsigned char *d, size_t n);   /* NEU 1.9 (22.12.2026): Anzahl der PS4-Spiele, -1 = Aufbau unbekannt */
/* F-116: ein PS4-Spiel beim Abgleich - da = sein Fortschritt liegt auf der PS5, neu = eben zurückgeholt, eintrag = aus dem Fortschritt gebaut (NULL = nicht lesbar), drin = steht danach richtig in der Liste */
typedef struct { const char *npwr; const unsigned char *eintrag; bool da, neu, drin; } ps4tr_spiel;
#define TRPUSER_FEST    0x240
#define TRPUSER_EINTRAG 0x110
int  kern_trpuser_neu(const unsigned char *titel, size_t tn, unsigned char *aus, size_t platz, const char **grund);
int  kern_trpuser_eintrag_aus(const unsigned char *titel, size_t tn, const unsigned char *trans, size_t rn, unsigned char aus[TRPUSER_EINTRAG], int stufen[4], const char **grund);
bool kern_trpuser_zeit_fremd(const unsigned char eintrag[TRPUSER_EINTRAG]);   /* F-122: diese Uhrzeit hat wohl nicht die PS5 geschrieben - dann beim Spiel nachsehen */
bool kern_trpuser_name(const unsigned char *d, size_t n, int i, char npwr[13]);
int  kern_trpuser_abgleich(unsigned char *d, size_t n, size_t platz, ps4tr_spiel *s, int sn, bool ganz, int aend[4], size_t *neu_n, const char **grund);
typedef struct { unsigned char *b; size_t n; int r; bool schreiben, summe, unbekannt; int nw[4]; const char *grund; } ps4tr_neu;   /* b, n = neue Liste (schreiben: sie ist anders), nw = neue Zusammenfassung (summe: sie ist anders), r = geänderte Einträge */
void kern_ps4tr_rechnen(const unsigned char *d, size_t n, const unsigned char *titel, size_t tn, ps4tr_spiel *sp, int bn, bool ganz, int sok, bool keine, const int sw[4], ps4tr_neu *aus);
bool kern_trpuser_summe(const unsigned char *d, size_t n, int werte[4]);
int   kern_trptitle_erspielt(const unsigned char *d, size_t n, int stufen[4], const char **grund);              /* erspielte Trophäen, -1 = Aufbau unbekannt */
bool  kern_ps4tr_zu(int r, bool verzeichnet, int noch);                                    /* NEU 2.1 (Prüfung 811): ist das Abbild nach dem Aushängen wirklich zu? */
const char *kern_trpuser_lage(arena *a, const unsigned char *d, size_t n, const int *sw, bool *gut);   /* NEU 2.1: Lage der Spiele-Liste in einer Zeile fürs Protokoll, ohne Trophäen-Zahlen */
int   kern_trpsummary_leer(const unsigned char *d, size_t n);                                                    /* 1 = nichts erspielt, 0 = erspielt, -1 = unklar */
int   kern_trpsummary_werte(const unsigned char *d, size_t n, int werte[4]);                                  /* NEU 16.12.2026: Platin, Gold, Silber, Bronze; 1 = gelesen, -1 = anderer Aufbau */
int   kern_trpsummary_text(const int werte[4], char *aus, size_t max);                                           /* NEU 16.12.2026: neuer Inhalt im selben Aufbau, Länge oder -1 */
/* NEU 1.1 (BLOCKER PS5-Test 16.11.2026, Codex-Prüfung 345): was die vollständige Bereinigung mit dieser Wahl wirklich löscht - dieselbe Auswahl
 * wie kern_waehle_komplett, dieselben Pfade wie beim Löschen (ShadowMount "Spiel + Kachel" samt App-Datenspeicher), jeder Pfad einmal, je
 * Speicher, auf dem er liegt. Verändert nichts (auch aus dem Oberflächen-Faden). false = noch nicht alle Größen gezählt (Summen zu klein). */
typedef struct { long long bytes; int eintraege, spiele, spieldaten; } kern_kv;   /* spieldaten: NEU 1.7 - Spiele, deren Spieldaten hier wirklich mitgehen */
bool  kern_komplett_vorschau(kern *k, bool m2, bool usb, kern_kv aus[4]);
bool  kern_gewaehlt_bytes(kern *k, long long *aus);   /* NEU 1.1 (Codex-Prüfung 346): Summe der Gewählten, false = nicht alles gezählt */  /* NEU 1.0.7: dieselbe Regel wie kern_waehle_komplett (ohne Trophäen-Listen) */
int   kern_komplett_ort(const eintrag *f);                /* NEU 1.0.7: Ort der Daten (ShadowMount-Kachel: intern) */
int   kern_komplett_pakete(kern *k, bool *bedingt);
bool  kern_selbst_gesperrt(const eintrag *f);            /* NEU 1.0.7: PS5 Cleanup selbst (wird zum Schluss entfernt) */       /* NEU 1.0.7: Trophäen-Listen installierter Spiele; bedingt = es gibt Spiele außerhalb der internen SSD */
int   kern_anzahl_jailbreak(kern *k, bool m2, bool usb); /* NEU 1.1 */
void  kern_jailbreak_dazu(kern *k, bool m2, bool usb);   /* NEU 1.1: Jailbreak-Einstiege zur vollständigen Bereinigung dazu */
const char *kern_sm_mit(void);                       /* SM_MIT */
const char *kern_sm_ohne(void);                      /* SM_OHNE */
pliste kern_sm_gewaehlt(kern *k);                    /* SmGewaehlt */
void  kern_setze_sm_spieldateien(kern *k, bool mit); /* SetzeSmSpieldateien */
pliste kern_ext_gewaehlt(kern *k);                   /* NEU 1.0.6: gewählte Einträge auf M.2/USB/USB-Stick (statt M2Gewaehlt) */

/* ---- Größen (Ausfuehren.cs) ---- */
void kern_groessen_zuruecksetzen(kern *k);           /* GroessenZuruecksetzen */
bool kern_pfad_gezaehlt(kern *k, const char *p);     /* PfadGezaehlt */
groesse *kern_eintrag_groesse(kern *k, const eintrag *f, bool wieGefunden);  /* EintragGroesse (NULL = noch nicht alles gezählt) */
groesse *kern_eintrag_groesse_in(kern *k, arena *ar, const eintrag *f, bool wieGefunden);
long long kern_app_daten_bytes(kern *k, const eintrag *f);   /* NEU 1.8: Anteil des App-Datenspeichers (intern) an der Zeile Spieldatei, 0 = keiner */
bool     kern_bytes_je_ort(kern *k, long long aus[4]);       /* NEU 1.0.8 (4.2): Gefundenes je Speicherort, jeder Pfad einmal; false = noch nicht alles gezählt */   /* NEU 1.1: dasselbe, Speicher aus ar */
void kern_groessen_im_hintergrund(kern *k, bool (*stopp)(void *), void *stopp_ctx, void (*fertig)(void *, eintrag *), void *fertig_ctx);
groesse kern_ermittle_groessen(kern *k);             /* ErmittleGroessen */
double kern_zaehl_dauer(kern *k);                    /* NEU 2.1 (F-118): Sekunden, die seit dem letzten Nachschauen gezählt wurde (auch nach einer Unterbrechung) */
const char *kern_groesse_text(arena *a, long long bytes);   /* GroesseText */
const char *kern_groesse_satz(arena *a, groesse g);          /* GroesseSatz */
const char *kern_freigeraeumt_text(arena *a, groesse g);     /* FreigeraeumtText */
const char *kern_zahl_n0(arena *a, long long v);           /* {0:N0} wie .NET (NEU 1.1, nur Anzeige) */

/* ---- Löschen / ShadowMount (Kern.cs, Ausfuehren.cs) ---- */
void      kern_verbinden(kern *k, zugriff *z);       /* neue "Verbindung" (Liste muss neu gesucht werden) */
smzustand kern_shadowmount_anhalten(kern *k);        /* ShadowMountAnhalten */
ergebnis  kern_fuehre_loeschung(kern *k, bool (*weiter)(void *), void *weiter_ctx);   /* FuehreLoeschung */

/* ---- Konsole (Kern.cs) ---- */
typedef enum { KOPPLUNG_BESTAETIGT, KOPPLUNG_KEINE, KOPPLUNG_UNKLAR, KOPPLUNG_NICHT_AUSLESBAR } kopplungsart;
const char  *kern_modell_typ(arena *a, const char *m);              /* ModellTyp */
bool         kern_modell_digital(arena *a, const char *m);          /* ModellDigital */
const char  *kern_modell_reihe(const char *typ, bool digital);      /* ModellReihe */
const char  *kern_modell_zeile(arena *a, const char *m);            /* NEU 1.0.6: "CFI-7021 · Europa · seit Nov. 2024" */
const char  *kern_modell_name(kern *k, const char *sonst);         /* NEU 1.5: "PS5 Pro (erstes Modell)"; sonst = Text bei unbekanntem Modell */
const char  *kern_modell_nr(arena *a, const char *m);              /* NEU 1.5: "CFI-7021" / "Modellnummer nicht lesbar" (CFI-ZDD1) */
const char  *kern_laufwerk_unter(kern *k);                         /* NEU 1.5: zweite Zeile der Laufwerks-Karte */
int          kern_laufwerk_art(kern *k);                           /* NEU 1.5: 1 grün (Laufwerk da), 0 neutral, 3 offen/unklar */
const char  *kern_laufwerk_text(kern *k);                           /* LaufwerkText */
kopplungsart kern_kopplungs_stufe(kern *k);                         /* KopplungsStufe */
const char  *kern_kopplungs_text(kern *k);                          /* KopplungsText */

/* ---- Selbstschutz (NEU 1.1) ---- */
extern const char KERN_KENNUNG[];
#define KERN_SUCHE_SCHRITTE 12   /* NEU 1.1: so viele Schritte meldet die Suche (SUCHE_SCHRITT) */
#define KERN_SUCHE_TEILE 1000    /* NEU 1.1: Sicherheitsprüfung in Tausendsteln (Anteile je Ort und Unterordner, kern_selbstschutz.c) */
/* NEU 2.0 (F-048, da_Chris86 29.12.2026 21:59, Video von der .44: nach 1,5 s 1852 Einträge bei 1 %, dann 7 s fest auf 3 %, in 7 s auf 100 %, und "noch etwa
 * 48 Sek." zwei Sekunden vor dem Ende): bis dahin hing die Anzeige an festen Anteilen je Schritt (Messung vom 16.11.2026 auf einer fast leeren Konsole).
 * Jetzt laufen Prozent und Restzeit nach der Zeit: vergangen gegen das, was noch kommt. erw = erwartete Dauer je Schritt in ms - vom letzten
 * Nachschauen dieser Sitzung, vorher Richtwerte (kern_suche_richtwerte). el = so lange läuft der Schritt schon, f = sein gemessener Anteil 0..1
 * (Programme nach gelesenen Byte, Größen nach gezählten Einträgen), unter 0 = nicht messbar. Dauert ein Schritt länger als erwartet, rückt die
 * Anzeige langsamer weiter, bleibt aber nie stehen. Nur Anzeige. */
static inline long kern_suche_rest_ms(const unsigned *erw, int schritt, long el, double f, long ef, long voll)   /* ef = so lange wird f schon gemessen (Zählen beginnt erst nach dem Aufbau der Liste); voll = nach so vielen ms gilt beim Zählen nur noch die Messung */
{
    long r = 0, hier, mind = el / 8 + 40;
    schritt = schritt < 0 ? 0 : schritt > KERN_SUCHE_SCHRITTE ? KERN_SUCHE_SCHRITTE : schritt;
    for (int s = schritt + 1; s <= KERN_SUCHE_SCHRITTE; s++) r += (long)erw[s];
    hier = (long)erw[schritt] - el; if (hier < mind) hier = mind;
    if (f > .02 && ef > 300) {
        /* Größen: die ersten Einträge sind die großen Ordner (.44, 29.12.2026 22:49: 6 % der Einträge brauchten 40 % der Zeit, die Restzeit sprang von 5 auf 20 s) -
         * darum zählt die Messung erst nach und nach statt der erwarteten Dauer. Programme werden nach Byte gemessen, das gilt sofort */
        double w = schritt == 10 || f >= 1. ? 1. : (f - .1) / .4, z = (double)ef / (double)(voll > 0 ? voll : 1); if (z > w) w = z; if (w > 1.) w = 1.;
        hier = (long)((1. - w) * (double)hier + w * (f >= 1. ? 0. : (double)ef * (1. - f) / f));
    }
    return r + hier;
}
/* Stand nach dt ms: p läuft so schnell, dass es nach "rest" bei 100 ankommt - kürzt sich die Restzeit, wird es schneller statt zu springen; dauert etwas länger, wird es
 * langsamer statt stehen zu bleiben. Höchstens 99,4: die 100 gibt es erst, wenn das Nachschauen wirklich fertig ist */
static inline double kern_suche_weiter(double p, long dt, long rest) { if (dt <= 0) return p; if (rest < 0) rest = 0; p += (100. - p) * (double)dt / (double)(rest + dt); return p > 99.4 ? 99.4 : p; }
/* Richtwerte für das erste Nachschauen einer Sitzung (.44, 29.12.2026 21:59, 2060 Einträge, USB-Laufwerk mit 832 Ordnern: 17,6 s); usb = ein USB-Laufwerk steckt */
static inline void kern_suche_richtwerte(unsigned *erw, bool usb)
{
    static const unsigned r[KERN_SUCHE_SCHRITTE + 1] = { 0, 600, 20, 150, 1600, 20, 20, 100, 7500, 2200, 1500, 300, 4500 };
    for (int s = 0; s <= KERN_SUCHE_SCHRITTE; s++) erw[s] = s == 8 && !usb ? 100 : r[s];
}
void kern_selbstschutz_ermitteln(kern *k);                     /* eigene feste Orte (Daten, App, Kachel) schützen, Schutz einschalten */
void kern_selbstschutz_eigener_pfad(kern *k, const char *p);   /* Startordner dieses Programms */
void kern_selbstschutz_im_speicher(kern *k);   /* NEU 1.3: Hintergrundprogramm - läuft im Arbeitsspeicher, hat keinen Ordner */
bool kern_selbstschutz_gesperrt(kern *k, const char *p);       /* darf NICHT gelöscht werden */
bool kern_selbstschutz_anbieten(kern *k, const char *p);       /* darf in der Liste stehen */
/* NEU 1.0.9 (#146): Daten-Ordner /data/<ordner> einer bekannten App? Name der App (NULL = keine), dazu ihre Kennung und - wenn darin
 * nachweislich eigene Dateien liegen - was ("deine heruntergeladenen Filme und Serien"), sonst NULL (kern_suche.c APP_DATEN) */
bool kern_rezept_aktiv(void);
void kern_rezept_aus(void);     /* NEU 1.0.10: vergessen */
void kern_rezept_frei(kern *k);
bool kern_rezept_genannt(const char *ordner);   /* NEU 1.0.10: nennt irgendein gelesenes Programm diesen Ordner? */ /* NEU 1.0.10: vergessen, wenn es zu dieser Suche gehört (kern_frei) */   /* NEU 1.0.10: Programme ohne Kachel wurden gelesen (kern_suche.c REZ) */
const char *kern_bekannte_app(const char *ordner, const char **id, const char **wichtig);
int kern_bekannte_app_ids(const char *ordner, const char **ids, int max);   /* NEU 1.0.10: alle Kennungen eines bekannten Ordners */
const char *kern_hb_app(const char *ordner, const char **id, const char **wichtig);   /* NEU 1.9: Daten-Ordner einer App in /data/homebrew */
sliste kern_sm_suchorte(kern *k);                                   /* NEU 1.7: alle Suchordner von ShadowMount+ (feste und aus der config.ini) */
bool kern_ordner_bekannt(const char *name);                       /* NEU 1.0.10: eigener Ordner eines bekannten Programms (Besitzer-Wechsel) */
bool kern_selbstschutz_enthaelt(kern *k, const char *p);       /* Geschütztes liegt darin -> aufklappen */
const char *kern_selbstschutz_hinweis(kern *k, bool komplett);   /* NEU 1.0.8 (F1): komplett = vollständige Bereinigung, sonst eigene Auswahl */
bool kern_selbstschutz_unlesbar(kern *k, const char *p);       /* NEU 1.0.6 Fix: p ist ein privater, nicht lesbarer Ordner (oder liegt darin) */
/* ---- NEU 1.0.9 (da_Chris86 08.11.2026 08:02/08:20): private Daten von Programmen (kern_privat.c, Zugriffsschicht: Besitzer-Wechsel) ---- */
void kern_privat_neu(kern *k);                                  /* Beginn einer Suche: die Zugriffsschicht fängt eine neue Liste an */
void kern_privat_markieren(kern *k);                            /* Ende der Suche: Einträge mit privaten Daten markieren, Protokoll */
void kern_privat_nachher(kern *k, const pliste *gewaehlt);      /* nach dem Löschen: was als Benutzer eines Programms gelöscht wurde */
bool kern_selbst_app(kern *k, const char *p);                    /* NEU 1.4: p ist die Kachel unserer App (Anzeige "PS5 Cleanup selbst") */
bool kern_selbst_eigen(kern *k, const char *p);                  /* NEU 28.10.2026: p gehört zu PS5 Cleanup selbst (liegt in/ist ein eigener Pfad) */
bool kern_selbst_da(kern *k, bool m2, bool usb);                                    /* NEU 28.10.2026: liegt noch etwas von PS5 Cleanup selbst auf der PS5? */
int  kern_selbst_entfernen(kern *k, bool m2, bool usb);                             /* NEU 28.10.2026: PS5 Cleanup ganz zum Schluss selbst entfernen (Fehlerzahl) */
int kern_alte_protokolle(kern *k);                     /* NEU 03.11.2026: so viele alte Protokolle von PS5 Cleanup liegen intern (ohne das laufende) */
int kern_alte_protokolle_weg(kern *k, bool m2);               /* NEU 03.11.2026: vollständige Bereinigung - alte Protokolle intern löschen; Rückgabe Fehler */
sliste kern_alte_protokolle_pfade(kern *k);           /* NEU 1.7 (Weg B): die alten Protokolle selbst - stehen als Einträge in der Liste */
bool kern_altes_protokoll(kern *k, const char *p);     /* NEU 03.11.2026: ist p ein altes Protokoll auf der internen SSD? */

/* ---- Arten, Ampel, kurzer Satz (NEU 1.0.7, kern_art.c) ---- */
void        kern_arten_setzen(kern *k);                     /* am Ende der Suche: Art und Rot je Eintrag */
int         kern_ampel(const eintrag *f);                   /* AMPEL_* */
const char *kern_folge(const eintrag *f);                   /* kurzer Satz neben der Zeile: was passiert danach */
const char *kern_zeile(arena *a, const eintrag *f);         /* Zeile in Alltagssprache (ohne Pfade/Marken) */
const char *kern_art_info(arena *a, const eintrag *f);      /* längerer Text für den Kasten unter der Liste (3 Sätze) */
bool        kern_nur_mit_spiel(kern *k, const eintrag *f);  /* Update/Zusatzinhalt eines noch installierten Spiels: geht nur mit dem Spiel */
const char *kern_endgueltig_satz(kern *k, arena *a);        /* "Danach endgültig weg: 12 Spielstände, ..." ("" = nichts Endgültiges gewählt) */
void        kern_sm_nach_auswahl(kern *k);                  /* gewählte ShadowMount-Kacheln: Spieldatei mit, wenn ihre Zeile gewählt ist */
const char *kern_name(arena *a, const eintrag *f);          /* NEU 1.0.8 (Arbeitsplan 2.6): nur der Name - ohne Ort, ohne "– Kachel", "– Spielstände" ... */
const char *kern_doppelt_text(arena *a, const eintrag *f);  /* NEU 1.0.8 (Arbeitsplan 2.4): " – doppelt: auch installiert auf der M.2-SSD" ("" = nur einmal da) */

/* ---- Blöcke für die Auswahl (NEU 1.0.8, kern_bloecke.c, Arbeitsplan 2.6, Entscheidung da_Chris86 04.11.2026 17:03/17:04) ----
 * Ein Block = eine Kachel (Spiel, App, Tool, Trophäen-Liste ...) mit allen Zeilen, die im selben Bereich darunter stehen. Nur Anzeige:
 * was gelöscht wird, ändert sich dadurch nicht. */
typedef struct {
    eintrag    *kopf;          /* erste Zeile des Blocks (bei einem Block aus einer Zeile: diese Zeile) */
    pliste      teile;         /* alle Zeilen des Blocks: der Kopf zuerst, dann seine Teile */
    long long   bytes;         /* Größe aller Teile zusammen - gilt nur, wenn groesse_da */
    bool        groesse_da;    /* alle Teile des Blocks sind gezählt */
    bool        gekappt;       /* eine der Größen wurde beim Zählen gekappt */
    const char *name;          /* nur der Name (A–Z und die zugeklappte Zeile) */
    bool        ohne_kachel;   /* NEU 1.0.8 (2.3): Tool ohne Kachel - Daten-Ordner mit Payload-Datei ("2 Teile · ohne Kachel") */
    int         gruppe;        /* NEU 1.0.10: 0 = Programm, 1 = einzelne Programmdatei ohne Kachel (steht unter Apps darunter) */
    int        *ebene;         /* NEU 1.1 (da_Chris86 16.11.2026 15:55): je Teil (wie teile) 0 Kopf, 1 Teil, 2 Kopf einer Untergruppe (Teil mit
                                * eigener Kachel, z. B. ein Playden-Spiel), 3 Teil dieser Untergruppe; NULL = alles 1 */
    int         sammel;        /* NEU 2.0 (E-2712-18): nur aus kern_reiter_titel - 0 ein Block wie oben; SAMMEL_*: Programme, die an einem Ort liegen */
    const char **auch;         /* NEU 2.0 (E-2712-18): nur bei sammel, je Teil (wie teile) der Name der Kachel bzw. des Orts, wo noch eine Kopie liegt (NULL = keine) */
} kblock;
enum { SAMMEL_GELADEN = 1, SAMMEL_HOCH = 2, SAMMEL_STICK = 3 };   /* vom Payload-Verwalter heruntergeladen, selbst zu ihm hochgeladen, auf dem USB-Stick */
enum { SORT_GROESSTE = 0, SORT_AZ = 1 };
eintrag    *kern_kopf_von(kern *k, const eintrag *f, int kat);   /* Zeile, unter der f im Bereich kat steht (NULL = steht für sich) */
int         kern_bloecke(kern *k, arena *a, int kat, int sortierung, kblock **aus);   /* Blöcke des Bereichs kat; Rückgabe: Anzahl */

/* ---- Reiter und Titel-Kacheln (NEU 2.0, Arbeitsplan N3, kern_reiter.c) - nur Anzeige ----
 * Spiele = Bereich 1, Medien = Bereich 6 (Erkennung unverändert; Programme ohne Kachel je mit eigener Kachel), Weiteres = 2, 3, 5, 7 und was
 * zu keinem Titel gehört.
 * Bilder & Videos stehen in der Kachel ihres Titels (nur über AufnSpiel oder eine Titel-Kennung im Text; Systemmenü, Vorschaubilder ohne
 * Aufnahme, leere Zwischenordner: Weiteres). Spielstände und Trophäen stehen seit der Entscheidung da_Chris86 26.12.2026 22:43 unter
 * Weiteres (je eine Kachel über alle Spiele), nicht mehr in der Kachel ihres Titels. */
enum { REITER_SPIELE = 0, REITER_MEDIEN = 1, REITER_WEITERES = 2 };
typedef struct {
    const char *id;            /* Kennung des Titels (Weiteres: "KAT<n>") */
    const char *name;
    int         reiter;        /* REITER_* */
    int         kat;           /* nur Weiteres: Bereich der Kachel */
    bool        installiert;   /* Spiel bzw. App ist noch da (ein Block aus Bereich 1 oder 6, der kein Block "nur PKG-Dateien" ist) */
    bool        nur_pkg;       /* NEU 2.0 (Konsolentest .43 26.12.2026): nicht installiert, davon liegen nur Installationsdateien (PKG) da
                                * (Kopf PkgOhneSpiel) - dann ist installiert false; eigener Abschnitt zwischen Installiert und Resten */
    bool        ohne_kachel;   /* NEU 2.0 (27.12.2026, da_Chris86 15:36/15:40: "da wo es hingehört ... wie bei der 1.9"): Programm ohne Kachel auf der
                                * PS5 - eigene Kachel unter Medien, eigener Abschnitt nach den installierten Apps (installiert ist dann false) */
    bool        verwalter;     /* NEU 2.0 (E-2712-18): Kachel eines Payload-Verwalters - seine Downloads (SAMMEL_GELADEN) und selbst Hochgeladenes stehen darin */
    bool        stick;         /* NEU 2.0 (E-2712-18): Kachel "Programme auf dem USB-Stick" (ohne_kachel ist dann auch gesetzt) */
    kblock     *haupt;         /* der Block des Spiels bzw. der App (NULL = nicht mehr da; bei nur_pkg der Block der Installationsdateien) */
    pliste      bloecke;       /* kblock* - Hauptblock zuerst, dann Bilder & Videos (Weiteres: die Blöcke des Bereichs) */
    int         anz[KAT_ANZ + 1];   /* Zeilen je Bereich */
    long long   bytes;
    bool        groesse_da;
} ktitel;
int         kern_reiter_von_kat(int kat);
const char *kern_block_kennung(kern *k, arena *a, const kblock *b);   /* Titel eines Blocks, NULL = keiner */
const char *kern_leerer_spielordner(arena *a, const eintrag *f, char id[10]);   /* E-2912-07: leerer Ordner eines deinstallierten Spiels: "Stray (CUSA24899)", id = seine Kennung; sonst NULL */
const char *kern_rest_spiel(kern *k, arena *a, const eintrag *f);              /* E-3012-04: Kennung des einen Spiels, zu dem ein Rest unter Sonstiges gehört; sonst NULL */
const char *kern_rest_spiel_name(kern *k, arena *a, const char *id);
bool        kern_cleanup_protokoll(const eintrag *f);         /* E-2912-07: Protokolldatei oder Merkliste von PS5 Cleanup (nie ein Ordner, nie die Sicherung) */
int         kern_reiter_titel(kern *k, arena *a, int reiter, int sortierung, ktitel **aus);
int         kern_vergleich_namen(const char *x, const char *y);  /* A–Z: Groß/klein egal, Ä wie A, ß wie ss, Zahlen nach Wert */
/* NEU 1.3 (da_Chris86 21.11.2026 18:28: "die zwei Einträge sind unter Apps - wieso nicht beim Jailbreak?"): die Programme, mit denen WK Store bzw.
 * WK Autoloader Store eingerichtet und wieder entfernt wird (WK_Store_V*.elf, WK_Store_Restore_V*.elf, WK_Autoloader_Store_*.elf), selbst in
 * einen Payload-Verwalter hochgeladen. Sie gehören in den Block des Einstiegs - nur wenn der Einstieg eingerichtet ist (kern_art.c wkstore_block). */
#define JB_WKSTORE_PROG "(?i)^/user/data/[^/]+/payloads/local/wk[-_ ]?(autoloader[-_ ]?)?store([-_ ]?restore)?([-_ ]?v?\\d[\\w.]*)?(\\.elf)?$"   /* Codex-Prüfung 527 (3): nicht WK_Storefront, wk_store_notes */
const char *kern_folge_kurz(const eintrag *f);               /* NEU 1.0.8 (4.3): kurzes Schildchen der Zeile ("neu installieren", "endgültig weg") */
bool kern_programme_beenden_noetig(const pliste *gewaehlt);   /* NEU 1.5: nur Spielstände/Trophäen/Bilder gewählt -> false, die nachgeladenen Programme laufen weiter */
/* NEU 2.0 (da_Chris86 28.12.2026 18:23: "normalerweise müsste ja das Spiel geschlossen werden"): zu welchen Spielen/Apps gehört ein Eintrag (Kachel,
 * Spielstand, Trophäen), welche davon sind gerade offen, und wie heißen sie */
void kern_titel_aus_pfad(kern *k, arena *a, int kat, const char *p, sliste *ids);
bool kern_npwr_ohne_suche(kern *k);                          /* NEU 2.0 (Durchsicht 29.12.2026): NPWR_ALLE füllen, wenn noch nicht nachgeschaut wurde (Zurückholen gleich nach dem Start); false = nicht ganz lesbar */
bool kern_npwr_installiert(kern *k, const char *np);         /* nennt ein installiertes Spiel diese Trophäen-Liste ("NPWR12345_00")? */
const char *kern_name_zu_kennung(kern *k, arena *a, const char *id);   /* Name aus Sonys Angaben, "" = keiner; wirft nie */
void kern_titel_sammeln(kern *k, arena *a, const eintrag *f, sliste *ids);
sliste kern_titel_offen(kern *k, arena *a, const sliste *ids);
bool kern_titel_an(char *aus, size_t max, const char *id);
const char *kern_titel_name(kern *k, arena *a, const char *id);
const char *kern_titel_namen(kern *k, arena *a, const sliste *ids);   /* "DRIVECLUB, Grand Theft Auto III" */
const char *kern_laufende_gewaehlt(kern *k);   /* NEU 1.1 (da_Chris86 15.11.2026 07:11): sonst weiterlaufende Programme (Jailbreak, nanoDNS, Payload Manager, FTP-Server), deren Programm oder Datenordner gewählt ist - Namen mit Komma; sie werden dann auch beendet */
bool kern_jailbreak_in(const char *liste);
int kern_app_startordner(kern *k, const char *p, const char *id);    /* NEU 1.1: Startordner einer App in /system_ex/app (kern_art.c): 1 ja, 0 nein, 2 eingehängt, -1 nicht prüfbar */   /* NEU 1.1: ein Teil des Jailbreaks steht in der Liste von kern_laufende_gewaehlt - der Jailbreak läuft danach erst nach einem Neustart wieder */
bool kern_db_sicherung(const eintrag *f);   /* NEU 1.0.10 (da_Chris86 14.11.2026 10:40): Sicherungskopie von Sonys App-Datenbank, die ein Programm angelegt hat - nie automatisch gewählt, nur einzeln */
void kern_sha256(const void *d, size_t n, unsigned char out[32]);   /* NEU 1.1: Prüfsumme wie im Katalog eines Payload-Verwalters */
const char *kern_elf_katalog_schluessel(arena *a, const char *name);   /* NEU 1.1: Name einer ELF-Datei ohne Ordner, Endung, Version und Trennzeichen, klein; "" = zu kurz */
const char *kern_aufn_kennung(arena *a, const char *vorschau);   /* "AUF" + 12 Hex zum Pfad eines Vorschaubilds (suche/lauf.c) */
bool kern_archiv_stelle(arena *a, const char *basis, long long versatz, long long groesse, const char **datei, long long *ab);   /* F-055: Teil eines Sicherungsarchivs (zugriff_sicherung.c) */
const char *kern_elf_bildschluessel(arena *a, const char *pfad);   /* NEU 1.0.10 (da_Chris86 14.11.2026 13:13: "die bekommen doch, wenn sie entpackt werden, ein Symbol"): Schlüssel in BILD_ORT für das Kachelbild in einer ELF-Datei */
bool kern_verwalter_eigen(const eintrag *f, const char *v);   /* NEU 2.0 (E-2712-18, kern_reiter.c): Zeile des Payload-Verwalters selbst, v = "/user/data/<Verwalter>" */
bool kern_selbst_hochgeladen(const eintrag *f);   /* NEU 1.0.10: selbst in die Ablage eines Payload-Verwalters hochgeladen (payloads/local) */

/* ---- Sichern und Wiederherstellen (kern_sicherung.c) - NEU 1.9 (16.12.2026, doku/ENTWURF_SICHERN_WIEDERHERSTELLEN_1.9.md) ---- */
typedef struct { const char *pfad; bool ordner; long long groesse; char sha256[65]; unsigned modus, uid, gid; long long zeit; long long versatz; } si_datei;   /* versatz: NEU 1.9 - Beginn der Daten im Archiv des Stands (Ablage *.tar) */   /* Pfad auf der Konsole */
typedef struct { long long zeit; const char *ablage; si_datei *d; int dn; const char *zeilen; } si_stand;   /* ablage: Ordner dieses Stands in der Sicherung; zeilen: Sonys Listen-Zeilen (Text) */
typedef struct { const char *schluessel; int kat; const char *block, *text; bool jailbreak; const char *ps4tr; si_stand s[2]; int sn; } si_eintrag;   /* s[0] = neuester Stand */
/* NEU 1.9 (da_Chris86 23.12.2026, Firmware 14.xx): höchste Firmware, auf der PS5 Cleanup selbst geprüft wurde (Testkonsole .102, 13.60).
 * Darüber: Hinweis im Protokoll (ablauf.c) und nur anschauen - Testmodus bleibt an (app.c). Mit jeder bestätigten Firmware anheben. */
/* NEU 2.0 (28.12.2026, E-2812-05): eigene Grenze für PS4-Trophäen - Sichern, Zurückholen und einzelnes Löschen hängen eine Kopie des Trophäen-Abbilds
 * ein. Belegt auf 13.60 (1.9) und 14.23 (Konsole .43, DRIVECLUB, 28.12.2026). 14.40/14.42 offen gelassen (da_Chris86 28.12. 19:07: "wie soll es jemand
 * testen, wenn es gesperrt ist") - wird vor der Veröffentlichung an der .44 geprüft. Eine neue Firmware hier NICHT zusammen mit PS5C_FW_GEPRUEFT anheben,
 * sondern erst nach einem Test mit PS4-Trophäen */
#define PS5C_FW_PS4TR 1442
#define PS5C_FW_GEPRUEFT 1442
/* E-2912-09 (da_Chris86 29.12.2026 21:35: "für die Wiederherstellung dieser Daten braucht man ja Konto und Account-ID"): Konto in der Inhaltsliste - Nummer
 * auf ihrer PS5, Name, Account-ID (16 Hex, NULL = keine). Nach einer Neueinrichtung ist die Nummer neu, die Account-ID nicht */
typedef struct { const char *nr, *name, *id; } si_konto;
typedef struct { const char *version, *konsole, *konto, *firmware; si_eintrag *e; int n; bool neuer_format; const char *modell; si_konto *k; int kn; } si_inhalt;   /* neuer_format: Prüfung 729 P2-2 - Lesen scheiterte, weil von einer neueren Version */
enum { SI_FEHLT = 1, SI_GLEICH = 2, SI_NEUER = 3, SI_ANDERS = 4 };
const char *kern_sicherung_grund(void);   /* NEU 1.9: warum eine Spiel-Homebrew nicht angeboten wird ("" = kein Grund bekannt) */
bool  kern_sicherung_sicherbar(kern *k, const eintrag *f, bool mit_jailbreak);
bool  kern_sicherung_cleanup_pfad(const char *p);   /* NEU 1.9: Pfad von PS5 Cleanup selbst (nie sichern, nie zurückholen) */   /* Bereiche 2-6, 7 nur mit_jailbreak; nicht auf USB, nicht Geschütztes */
const char *kern_sicherung_schluessel(arena *a, const eintrag *f);              /* "<Bereich>:<Pfade sortiert, |>" */
const char *kern_sicherung_konto(arena *a, const si_eintrag *e);   /* E-2912-08: Konto eines gesicherten Eintrags (8 Hex-Zeichen) aus seinen Pfaden bzw. der Kontoangabe; NULL = keins/mehrere */
extern const char *(*kern_konto_kennung)(arena *a, const char *konto);   /* E-2912-09: Account-ID eines Kontos dieser PS5 (16 Hex), NULL = keine/nicht lesbar - nur lesen */
const si_konto *kern_sicherung_konto_daten(const si_inhalt *in, const char *nr);
bool kern_sicherung_konten_merken(arena *a, si_inhalt *in);   /* Name und Account-ID der Konten, die in der Liste vorkommen und auf dieser PS5 sind; true = etwas Neues */
const char *kern_konto_fernspiel(arena *a, const char *id);   /* Account-ID in der Schreibweise für Remote Play (Base64), NULL = keine */
const char *kern_sicherung_json(arena *a, const si_inhalt *in);                 /* inhalt.json */
bool  kern_sicherung_lesen_n(arena *a, const char *text, size_t laenge, si_inhalt *in, const char **grund);   /* NEU 1.9: ohne Abschluss-Null */
bool kern_sicherung_lesen(arena *a, const char *text, si_inhalt *in, const char **grund);
int   kern_sicherung_zustand(const si_stand *gesichert, const si_datei *jetzt, int jn);   /* SI_* */
const si_stand *kern_sicherung_stand_dazu(si_eintrag *e, const si_stand *neu, si_stand *weg_puffer);
int kern_sicherung_stand_dazu2(si_eintrag *e, const si_stand *neu, int max, si_stand weg[2]);   /* NEU 1.9: höchstens max Stände (1 oder 2), weg = herausgefallene; Zahl */
int kern_sicherung_staende(int kat);   /* NEU 1.9 (da_Chris86 19.12.2026): Spielstände 2 Stände (der davor wählbar), alles andere 1 */
si_eintrag *kern_sicherung_finde(si_inhalt *in, const char *schluessel);
extern const char *(*kern_konsole_kennung)(arena *a);
bool  kern_sicherung_pfad(const char *p);   /* NEU 1.9: Ordner der Sicherung (/mnt/usbN|extN/PS5-Cleanup-Sicherung) oder darin - wird nie gelöscht */   /* NEU 1.9: Kennung der Konsole für den Ordner der Sicherung (NULL = "PS5", am PC) */

#endif
