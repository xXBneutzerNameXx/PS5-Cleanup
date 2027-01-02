/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * zugriff.h - die Zugriffsschicht.
 *
 * 1.0.5 erledigt alles über wenige FTP-Grundbefehle (CWD, LIST, RETR, STOR,
 * SITE CHMOD, DELE, RMD, RMDA). Genau diese Grundbefehle bietet die
 * Zugriffsschicht an - mit FTP-artigen Antworten (Code + Text), damit die
 * Sitzung (sitzung.c) und der Kern 1:1 wie in 1.0.5 darauf aufbauen können.
 *
 * Umsetzungen:
 *   zugriff_datei   - direkt aufs Dateisystem. Auf der PS5 ohne Wurzel und
 *                     OHNE Schreib-/Löschbefehle (die sind nur mit
 *                     KERN_LOESCHEN eingebaut). Am PC mit Wurzel (Kopie eines
 *                     Testbaums) und denselben Fehlereinspielungen wie der
 *                     Test-FTP-Server miniftp4.py von 1.0.5.
 *   zugriff_sim     - Simulation: liest über eine andere Umsetzung, löscht
 *                     und schreibt aber nur "auf dem Papier" und führt
 *                     darüber Buch.
 */
#ifndef KERN_ZUGRIFF_H
#define KERN_ZUGRIFF_H

#include "basis.h"

/* NEU 1.1 (Schritt 5): was eine Antwort außer Code und Text sicher sagt. Bis 1.0.10 las der Kern das aus dem Text ("angenommen",
 * "bereits geändert:") - ein anders formulierter Text hätte die Meldung still verfälscht. Gesetzt wird es dort, wo die Antwort entsteht.
 *   ANTW_ANGENOMMEN: Sony hat einen Auftrag angenommen (oder hat nicht geantwortet) und kann noch im Hintergrund weiterarbeiten
 *   ANTW_VERAENDERT: vor dem Scheitern wurde schon etwas verändert (Einbindung der Kachel gelöst, Sonys Liste repariert)
 *   ANTW_DB_AUSGETRAGEN (NEU 1.3, Codex-Prüfung 459): zu 226 - die Kennung wurde aus Sonys Datenbank ausgetragen (Rest eines an Sony vorbei
 *                       gelöschten Spiels), zählt in der Abschlussmeldung als "aus Sonys Datenbank ausgetragen" */
enum { ANTW_ANGENOMMEN = 1u, ANTW_VERAENDERT = 2u, ANTW_DB_AUSGETRAGEN = 4u, ANTW_SPIEL_OFFEN = 8u, ANTW_FALSCHE_ART = 16u, ANTW_ANDERS = 32u, ANTW_REGEL = 64u };   /* ANDERS: NEU 2.1 (E-0101-02) - Sonys Datenbank oder Datei ist anders aufgebaut als bekannt: bewusst in Ruhe gelassen */   /* FALSCHE_ART: NEU 2.1 - Datei-Befehl auf einen Ordner oder umgekehrt, nichts versucht (der Kern probiert erst das eine, dann das andere) */   /* SPIEL_OFFEN: NEU 1.9 (#2018) - Spielstand in Benutzung, das Spiel ist offen */
/* REGEL: NEU 2.1 (Prüfung 803) - nach fester Regel abgelehnt (gerade geöffnet, letztes PS4-Spiel des Kontos, hier nicht möglich), nichts ging schief */
typedef struct { int code; const char *text; unsigned art; } antwort;   /* text wie FTP: "550 no"; art: ANTW_... (0 = nichts davon) */
typedef struct { const char *name; bool ordner, link; long long groesse; } kdatei;
#define GROESSE_OFFEN (-1LL)   /* NEU 2.1 (G1): kdatei.groesse noch nicht nachgesehen - siehe zugriff_groessen_spaeter */
typedef struct { kdatei *e; int n; } kdliste;

/* NEU 1.1 (Schritt 5.1): die Befehle für z->befehl an EINER Stelle. Der Wortlaut bleibt genau wie bis 1.0.10 (FTP-Befehle,
 * Mitschnitte und Rückmeldungen enthalten ihn) - ein vertippter Name fällt jetzt beim Übersetzen auf statt erst auf der PS5.
 * Bedeutung der Befehle: weiter unten bei der jeweiligen Funktion. */
#define BEF_CHMOD_777             "SITE CHMOD 777"
#define BEF_EINGETRAGEN_FRAGE     "SITE EINGETRAGEN?"
#define BEF_KACHEL_DB             "SITE KACHEL-DB"
#define BEF_KACHEL_DB_FRAGE       "SITE KACHEL-DB?"
#define BEF_LAEUFT_FRAGE          "SITE LAEUFT?"
#define BEF_MEDIUM                "SITE MEDIUM"
#define BEF_MEDIUM_FRAGE          "SITE MEDIUM?"
#define BEF_ORT_FRAGE             "SITE ORT?"   /* 502 = in dieser Fassung nicht eingebaut (Simulation) */
#define BEF_PLAYDEN_AUSTRAGEN     "SITE PLAYDEN-AUSTRAGEN"
#define BEF_PLAYDEN_ENDE          "SITE PLAYDEN-ENDE"
#define BEF_PLAYDEN_PROBE         "SITE PLAYDEN-PROBE"
#define BEF_PLAYDEN_PRUEFEN       "SITE PLAYDEN-PRUEFEN"
#define BEF_PLAYDEN_PRUEFEN_FRAGE "SITE PLAYDEN-PRUEFEN?"
#define BEF_PLAYDEN_FRAGE         "SITE PLAYDEN?"
#define BEF_PRIVAT                "SITE PRIVAT"
#define BEF_PRIVAT_LISTE_FRAGE    "SITE PRIVAT-LISTE?"
#define BEF_PRIVAT_NEU            "SITE PRIVAT-NEU"
#define BEF_PRIVAT_FRAGE          "SITE PRIVAT?"
#define BEF_PS4MOUNT_FRAGE        "SITE PS4MOUNT?"
#define BEF_PS4TR                 "SITE PS4TR"            /* so fangen alle an, die Sonys Liste der PS4-Spiele betreffen; allein kein Befehl (bis 2.0: ein Spiel austragen) */
#define BEF_PS4TR_FRAGE           "SITE PS4TR?"
#define BEF_PS4TR_EINTRAG_FRAGE   "SITE PS4TR-EINTRAG?"   /* NEU 1.9 Sichern: Ordner -> "200 <Eintrag als Hex>" bzw. "200 -" (nicht in der Liste) */
#define BEF_PS4TR_FREI_FRAGE      "SITE PS4TR-FREI?"      /* NEU 1.9 (Prüfung 699): "<Konto>" -> 200 = Trophäen nicht geöffnet, 550 = geöffnet/unklar */
/* NEU 2.1 (F-116): die eine Stelle, an der Sonys Liste der PS4-Spiele geändert wird - ersetzt Austragen, Eintragen und "Gesamtzähler einsetzen" von 1.9/2.0 */
#define BEF_PS4TR_ABGLEICH        "SITE PS4TR-ABGLEICH"   /* "<Konto> <weg|stand|alles> <NPWR>,..." -> "200 <geändert> <offen>[ <NPWR>,...]" */
#define BEF_PS4TR_LAGE_FRAGE      "SITE PS4TR-LAGE?"      /* "<Konto>" -> "200 <Einträge ohne Fortschritt> <Fortschritt ohne Eintrag> <0 | 1 = Liste nicht lesbar | 2 = nicht lesbar und keine PS4-Trophäen da>[ <Einträge, die nicht zum Spiel passen (F-122)> <verdächtige Einträge, deren Spiel sich nicht öffnen ließ>]" */
/* NEU 1.9 (16.12.2026, Sichern und Wiederherstellen - kern/zugriff_sicherung.c): Pfade mehrerer Teile mit ZS_TRENNER getrennt */
#define BEF_STAT_FRAGE            "SITE STAT?"            /* Pfad -> "200 <f|d> <größe> <modus> <uid> <gid> <zeit>", 550 = nicht da/Verknüpfung */
#define BEF_SHA_FRAGE             "SITE SHA?"             /* Pfad -> "200 <größe> <sha256>" */
#define BEF_SICHERN_DATEI         "SITE SICHERN-DATEI"    /* "<Konsole>|<Ablage>" -> "200 <größe> <sha256> <modus> <uid> <gid> <zeit>" */
#define BEF_ZURUECK_ORDNER        "SITE ZURUECK-ORDNER"   /* "<Konsole>|<modus> <uid> <gid>" */
#define BEF_ZURUECK_DATEI         "SITE ZURUECK-DATEI"    /* "<Ablage>|<Konsole>|<modus> <uid> <gid> <zeit> <sha256>[ alt]", alt = den bisherigen Stand aufheben (ZURUECK-ALT) */
#define BEF_SICHERUNG_SYNC        "SITE SICHERUNG-SYNC"   /* NEU 1.9 (20.12.2026): "" - alles Geschriebene auf die Platten (sync), einmal je zurückgeholtem Eintrag */
#define BEF_ZURUECK_REST          "SITE ZURUECK-REST"     /* NEU 1.9: "<Konsole>" - liegengebliebene "<Konsole>.ps5c" eines unterbrochenen Zurückholens weg */
#define BEF_ZURUECK_ALT           "SITE ZURUECK-ALT"      /* NEU 2.1 (Prüfung 805 Nr. 4): "<Konsole>|weg" = den beim Ersetzen aufgehobenen Stand (<Konsole>.ps5c_alt) löschen, "<Konsole>|zurueck" = zurücklegen */
#define BEF_ZURUECK_RECHTE        "SITE ZURUECK-RECHTE"   /* NEU 1.9: "<Konsole>|<modus> <uid> <gid>" - Rechte eines eben angelegten privaten Ordners am Ende */
#define BEF_DB_ZEILEN_FRAGE       "SITE DB-ZEILEN?"       /* "<art>|<Liste>|<Schlüssel>" -> "200 <n>\n<INSERT ...>" (nur lesen) */
#define BEF_KACHEL_EINTRAGEN      "SITE KACHEL-EINTRAGEN" /* NEU 1.9 (da_Chris86 20.12.2026): "<Kennung>" - zurückgeholte Tool-Kachel bei Sony
                                                           * eintragen (ihre Dateien liegen schon in /user/app/<Kennung>) -> "200 1" eingetragen, "200 0" war schon da */
#define BEF_PKG_INSTALL           "SITE PKG-INSTALL"      /* NEU 1.9: "<app.pkg in der Sicherung>\x1f<Kennung>" -> "200 1" Installation läuft, "200 0" schon installiert;
                                                           * fertig ist sie, wenn SITE EINGETRAGEN? ja sagt und /user/app/<Kennung>/app.pkg so groß ist wie die Sicherung */
#define BEF_DB_EINTRAGEN          "SITE DB-EINTRAGEN"
#define BEF_FREI_FRAGE            "SITE FREI?"             /* NEU 1.9: "/mnt/usbN" bzw. "/mnt/extN" -> "200 <freie Byte>" (nur eingehängte Laufwerke) */
#define BEF_SICHERUNG_ORDNER      "SITE SICHERUNG-ORDNER"  /* NEU 1.9: Ordner in der Sicherung anlegen (mit allen Ordnern davor) */
#define BEF_SICHERUNG_ERSETZEN    "SITE SICHERUNG-ERSETZEN" /* NEU 1.9: "<neu>\x1f<Ziel>" im selben Ordner der Sicherung umbenennen (Inhaltsliste) */
#define BEF_ARCHIV_AUF            "SITE ARCHIV-AUF"       /* NEU 1.9: "<…/staende/X.tar>" - Archiv eines Stands anlegen (Teile X.tar.001 …, erst als .ps5c) */
#define BEF_ARCHIV_DAZU           "SITE ARCHIV-DAZU"      /* NEU 1.9: "<Konsole>" -> "200 <versatz> <größe> <sha256> <modus> <uid> <gid> <zeit>" bzw. Ordner "200 <versatz> d <modus> <uid> <gid> <zeit>" */
#define BEF_ARCHIV_ZU             "SITE ARCHIV-ZU"        /* NEU 1.9: Archiv abschließen (sichern auf die Platte, umbenennen) -> "200 <teile>" */
#define BEF_ARCHIV_WEG            "SITE ARCHIV-WEG"       /* NEU 1.9: offenes Archiv verwerfen */
#define BEF_ARCHIV_HOLEN          "SITE ARCHIV-HOLEN"     /* NEU 1.9: "<X.tar?ps5c@versatz:größe>|<Ziel in der Sicherung>|<sha256>" - eine Datei aus dem Archiv holen (PKG-Installation) */
#define BEF_SICHERUNG_WEG         "SITE SICHERUNG-WEG"     /* NEU 1.9: alten Stand (.../staende/...) bzw. liegengebliebene *.neu in der Sicherung löschen */     /* "<art>|<Liste>|<Schlüssel>|<INSERT ...>" -> "200 <n>" (0 = stand schon drin) */
#define ZS_TRENNER                '\x1f'
#define BEF_RECHTE_BESITZER       "SITE RECHTE-BESITZER"   /* NEU 1.5 (#744/#751): nur in Fassungen mit Löschen */
#define BEF_RECHTE_BESITZER_ZURUECK "SITE RECHTE-BESITZER-ZURUECK"   /* NEU 1.5 (Codex-Prüfung 601): die alten Rechte wieder */
#define BEF_SM_QUELLE_WEG         "SITE SM-QUELLE-WEG"
#define BEF_SPIELSTAND            "SITE SPIELSTAND"
#define BEF_SPIELSTAND_FRAGE      "SITE SPIELSTAND?"
#define BEF_UNINSTALL             "SITE UNINSTALL"
#define BEF_UNINSTALL_FRAGE       "SITE UNINSTALL?"
#define BEF_UPDATE                "SITE UPDATE"
#define BEF_UPDATE_FRAGE          "SITE UPDATE?"
#define BEF_ZUSATZ                "SITE ZUSATZ"
#define BEF_ZUSATZ_FRAGE          "SITE ZUSATZ?"
#define BEF_DELE                  "DELE"
#define BEF_NOOP                  "NOOP"
#define BEF_RMD                   "RMD"
#define BEF_RMDA                  "RMDA"
typedef struct zugriff zugriff;
/* NEU 2.0 (28.12.2026): Leser-Fäden setzen das - eine Datei, die sich nur mit einem Besitzer-Wechsel öffnen ließe, gibt dann Code 552 zurück (der
 * Hauptablauf liest sie danach selbst). Ein Wechsel gilt für das ganze Programm und gehört nicht in mehrere Fäden gleichzeitig */
extern _Thread_local bool zugriff_kein_wechsel;
struct zugriff {
    const char *art;
    bool parallel;   /* NEU 2.0 (28.12.2026): stuecke darf aus mehreren Fäden zugleich gerufen werden (echte Dateien; nie der Nachbau aus einem Mitschnitt) */
    /* CWD pfad: 250 = Ordner ist da und lesbar, 550 = nicht da/kein Ordner/verweigert */
    antwort (*cwd)(zugriff *z, arena *a, const char *pfad);
    /* LIST pfad: 226 = vollständig (aus), sonst Fehler (wie Daten() == null) */
    antwort (*liste)(zugriff *z, arena *a, const char *pfad, kdliste *aus);
    /* RETR pfad: 226 = gelesen */
    antwort (*lies)(zugriff *z, arena *a, const char *pfad, const unsigned char **daten, size_t *n);
    /* STOR pfad: 226 = geschrieben */
    antwort (*schreibe)(zugriff *z, arena *a, const char *pfad, const void *daten, size_t n);
    /* NEU 1.1 (Selbstschutz S2): nur die ersten bis zu n Bytes einer Datei lesen (Verknüpfung wird
     * nicht verfolgt). 226 = gelesen. Darf NULL sein (dann gibt es diese Möglichkeit nicht). */
    antwort (*kopf)(zugriff *z, arena *a, const char *pfad, size_t n, const unsigned char **daten, size_t *len);
    /* NEU 1.0.6 Fix (30.10.2026): enthält die Datei die Byte-Folge m? Liest stückweise (nie die ganze Datei in den Speicher).
     * 226 = gelesen (*ja), sonst Fehler. Darf NULL sein (dann liest die Sitzung die Datei ganz und gibt den Speicher gleich frei). */
    antwort (*enthaelt)(zugriff *z, arena *a, const char *pfad, const void *m, size_t ml, bool *ja);
    /* NEU 1.0.7 (03.11.2026, Beleg aus dem Programm einer Kachel - kern_suche.c beleg_aus_programmen): Datei stückweise lesen (je Stück
     * höchstens stueck Bytes) und jedes Stück an weiter() geben, am Ende einmal weiter(c, NULL, 0). Liefert weiter() false, wird sofort
     * aufgehört (Abbrechen). Nur lesen; eine Verknüpfung am Ende des Pfads wird nicht verfolgt. 226 = gelesen. Darf NULL sein. */
    antwort (*stuecke)(zugriff *z, arena *a, const char *pfad, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c);
    /* NEU 1.0.8 (Arbeitsplan 2.1, Spielname im exFAT-Abbild): n Bytes ab Stelle ab nach ziel lesen (Verknüpfung am Ende des Pfads wird
     * nicht verfolgt). *len = wirklich gelesen (am Dateiende weniger). 226 = gelesen. Darf NULL sein (dann gibt es das nicht). */
    antwort (*lies_ab)(zugriff *z, arena *a, const char *pfad, long long ab, size_t n, unsigned char *ziel, size_t *len);
    /* Befehl mit Pfad: "SITE CHMOD 777", "DELE", "RMD", "RMDA"; ohne Pfad: "NOOP" */
    antwort (*befehl)(zugriff *z, arena *a, const char *befehl, const char *pfad);
    void (*schliessen)(zugriff *z);
    void *zustand;
};

/* ---------------------------------------------------------------- Dateisystem */
typedef struct {
    const char *wurzel;          /* "" auf der PS5; am PC der Ordner mit der Testbaum-Kopie */
    bool sortiert;               /* Ordnerliste nach Namen sortieren (wie miniftp4.py) */
    bool ordnergroesse_null;     /* Ordner mit Größe 0 melden (wie miniftp4.py unter Windows) */
    bool test_einspielungen;     /* Umgebungsvariablen wie miniftp4.py: DENY, FAILLIST, FAILDEL,
                                    STOPFAIL, DIEON, FAKELINKS, FAKESM, RMDA */
    const char *test_hier;       /* Ordner, in dem faillist.on liegt */
} datei_optionen;

zugriff *zugriff_datei(const datei_optionen *o);
/* F-147 (da_Chris86 02.01.2027: "Puffer muss da sein, sonst kommt der eine dem anderen nicht hinterher"): Sonys Löschdienst antwortet, und kurz danach verschwinden noch
 * Begleitdateien, Vorschaubild und der leere Ordner. Darauf warten (alle 10 ms nachsehen, höchstens ms), bevor PS5 Cleanup dort selbst weitermacht. pfad: die Aufnahme,
 * vorschau: ihr Vorschaubild ohne Endung (.jpeg/.jxr). Liegen im Ordner noch andere Aufnahmen, bleibt er - dann wird nur auf die eigenen Dateien gewartet. Nur lesen. */
void zugriff_medium_ausklingen(const char *pfad, const char *vorschau, int ms);

/* NEU 1.0.6 (da_Chris86 28.10.2026): Kacheln über Sonys Deinstallations-Dienst entfernen - wie das PS5-Menü,
 * damit keine Geisterkachel bleibt. Befehle über z->befehl:
 *   "SITE UNINSTALL?" ohne Pfad   -> 200 = den Dienst gibt es hier, 502 = gibt es nicht (PC, Windows/FTP)
 *   "SITE UNINSTALL?" Kennung     -> 200 = darf über Sony entfernt werden, 550 = nicht (Text sagt warum)
 *   "SITE UNINSTALL"  App-Ordner  -> Auftrag an Sony für die Kennung des Ordners; 200 = angenommen (Sony löscht danach)
 *                                    553 = Sony hat den ersten Auftrag ausdrücklich abgelehnt, nichts angenommen (NEU 1.0.10, Codex-Prüfung 171)
 *                                    226 = NEU 1.0.7: Sony führt die Kennung nicht im Menü und app.db kennt sie auch nicht
 *                                    (Reste ohne Kachel) - nichts beauftragt, die Dateien darf der Kern selbst löschen
 * Die Simulation gibt nur die Prüfungen weiter und führt den Auftrag selbst "auf dem Papier" aus.
 * Auf der PS5 setzt die Oberfläche die Funktion (app/plattform_ps5.c); NULL = kein Dienst.
 * Test am PC (test_einspielungen): Umgebungsvariable UNINSTALL=ok|ablehnen|langsam, UNINSTALL_NIE=<Kennung>. */
extern antwort (*zugriff_sony_deinstallieren)(arena *a, const char *id, bool nur_pruefen);
/* NEU 1.0.10 (da_Chris86 12.11.2026 21:56, TabShifter TBSH00001): Homebrew-Kachel, die ein Programm direkt in Sonys Datenbanken eingetragen hat
 * und deren Entfernen Sony ablehnt, gezielt aus app.db und appinfo.db austragen (app/spielstand_db.c kachel_db_austragen: alles oder nichts,
 * nur bekannte Stellen, ohne Sony-Paket, vorher und nachher geprüft). Befehle über z->befehl:
 *   "SITE KACHEL-DB?" Kennung -> 200 = austragbar (ändert nichts), 550 = nicht (Text sagt warum), 502 = in dieser Fassung nicht eingebaut
 *   "SITE KACHEL-DB"  Kennung -> 200 = ausgetragen, sonst nichts geändert (nur Fassungen mit Löschen)
 * Die Plattform setzt zugriff_kachel_db (nur die echte Fassung der PS5; Tests setzen ihn selbst). Die Simulation gibt nur "?" weiter. */
extern antwort (*zugriff_kachel_db)(arena *a, const char *id, bool nur_pruefen);
/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40, Zusatzinhalte): Sony führt installierte Zusatzinhalte in addcont.db. Werden nur ihre Ordner gelöscht,
 * bleibt Sonys Eintrag (ps4mount docs/superpowers/specs/2026-10-23-dlc-internal-install-design.md: sceAppInstUtilAppUnInstallAddcont(Kennung,
 * Name) entfernt Eintrag UND Dateien, auf der PS5 bestätigt). Darum wie bei Kacheln zuerst Sony, nachweisen, dann die Dateien. Arg = "<Kennung>"
 * (alle Zusatzinhalte des Spiels) oder "<Kennung>/<Name>" (Name = dir_name in addcont.db = Ordnername unter addcont/<Kennung>):
 *   "SITE ZUSATZ?" Arg -> 200 = Sony führt so viele (Text), 226 = Sony führt keinen, 550 = Liste nicht lesbar, 502 = nicht eingebaut. Ändert nichts.
 *   "SITE ZUSATZ"  Arg -> jeden davon über Sony austragen, danach in addcont.db nachsehen: 200 = alle weg, 226 = Sony führte keinen,
 *                         551 = ein Teil ist schon ausgetragen (teilweise), sonst 550 (Text sagt, was blieb). Nur Fassungen mit Löschen.
 *                         Der Kern beauftragt nur Ordner auf dem internen Speicher und je Zusatzinhalt (Name) einzeln (Codex-Prüfung 172).
 * Die Plattform setzt zugriff_zusatz (nur die echte Fassung der PS5). Test am PC: ZUSATZ=ok|keins|ablehnen|teil. Die Simulation gibt nur "?" weiter. */
extern antwort (*zugriff_zusatz)(arena *a, const char *arg, bool nur_pruefen);
/* NEU 1.1 (da_Chris86 15.11.2026 07:21; Vorbild ps5upload payload/src/register.c uninstall_patch und storage_cleanup.c, GPL-3.0): das Update eines
 * installierten Spiels über Sonys Dienst entfernen (sceAppInstUtilAppUnInstallPat, mit ShellCore-Kennung) - Sony trägt es aus und löscht seine
 * Dateien. Werden nur die Dateien gelöscht, führt Sony das Update weiter. Arg = Pfad des Update-Ordners <Speicher>/user/patch/<Kennung>:
 *   "SITE UPDATE?" Pfad -> 200 = über Sony entfernbar, 226 = das Spiel ist bei Sony nicht installiert (nur ein Rest: Dateien selbst löschen),
 *                          550 = nicht prüfbar, 502 = nicht eingebaut. Ändert nichts.
 *   "SITE UPDATE"  Pfad -> 200 = über Sony entfernt (Ordner nachweislich weg), 226 wie oben, 550 = abgelehnt (Text), 551 = angenommen, nach
 *                          5 Minuten noch da (offen). Nur Fassungen mit Löschen.
 * Die Plattform setzt zugriff_update (nur die echte Fassung der PS5). Test am PC: UPDATE=ok|keins|ablehnen|langsam. Die Simulation gibt nur "?" weiter. */
extern antwort (*zugriff_update)(arena *a, const char *pfad, bool nur_pruefen);
/* NEU 1.1 (Codex-Prüfung 328): führt Sony eine Kennung noch - im PS5-Menü (sceAppInstUtilAppExists) oder in app.db? Live, direkt vor dem Löschen
 * eines Startordners ohne Kachel (die Titel-Liste der Suche kann veraltet oder unvollständig sein). Nur lesen.
 *   "SITE EINGETRAGEN?" Kennung -> 226 = weder im Menü noch in app.db, 200 = Sony führt sie, 550 = nicht prüfbar, 502 = nicht eingebaut
 * Die Plattform setzt zugriff_eingetragen (nur Fassungen mit Löschen). Test am PC: EINGETRAGEN=nein|ja|unklar. Die Simulation gibt es weiter. */
extern antwort (*zugriff_eingetragen)(arena *a, const char *id);
/* NEU 1.1 (Codex-Prüfung 318): "SITE ORT?" Pfad - liegt der Pfad so, wie ihn die Löschschicht anfassen würde? Derselbe Weg wie beim Löschen
 * (ohne Verknüpfung geöffnet, keine Einbindung auf dem Weg außer echten Speicherwurzeln, das Ziel selbst keine Verknüpfung und kein
 * eingehängter Ordner; die Einhängeliste des Systems zuerst). 200 = ja, 451 = Verknüpfung oder Einbindung, 452 = Einhängeliste nicht lesbar,
 * 550 = nicht prüfbar. Ändert nichts. Test am PC: EINGEHAENGT=<Ordner>. */
/* NEU 1.0.7 (da_Chris86 01.11.2026: Bilder, Videos und Spielstände ohne leere Einträge entfernen, kein Datenbank-Neuaufbau;
 * PS5-Tests 01.11.2026 17:53-18:24 bestanden). Befehle über z->befehl:
 *   "SITE MEDIUM?"     ohne Pfad -> 200 = Sonys Löschdienst für Bilder/Videos ist da (nur PS5 Cleanup auf der PS5), 502 = nicht
 *   "SITE MEDIUM?"     Datei     -> 200 = diese Aufnahme darf über Sony gelöscht werden, 550 = nicht (Text sagt warum)
 *   "SITE MEDIUM"      Datei     -> Sony löscht die Aufnahme samt .meta/.dat und Vorschaubild und trägt sie aus der Mediengalerie
 *                                   aus; 200 erst, wenn die Dateien nachweislich weg sind; 551 = Sony hat (vielleicht)
 *                                   angenommen, ist aber nicht fertig - der Rest bleibt
 *   "SITE SPIELSTAND?" ohne Pfad -> 200 = Sonys Spielstand-Liste (savedata.db) kann ausgetragen werden (nur PS5), 502 = nicht
 *   "SITE SPIELSTAND?" Ordner    -> 200 = darf ausgetragen werden (Spiel läuft nicht, Liste da), 550 = nicht (Text sagt warum)
 *   "SITE SPIELSTAND"  Ordner    -> Liste auf den USB-Stick sichern, dann alle Einträge dieses Spielstand-Ordners austragen;
 *                                   200 = erledigt. Die Dateien löscht danach der Kern (erst Eintrag, dann Dateien - nie umgekehrt)
 * Ordner = /user/home/<Benutzer>/savedata[_prospero]/<Titel>. NULL = kein Dienst (PC, Windows) - dann bleiben solche Einträge
 * unverändert. Die Simulation gibt nur die Prüfungen weiter. Test am PC: MEDIEN=ok|ablehnen|langsam (MEDIEN_NIE=<Dateiname>),
 * SPIELSTAND=ok|ablehnen|belegt. */
extern antwort (*zugriff_medium_loeschen)(arena *a, const char *pfad, bool nur_pruefen);
extern antwort (*zugriff_spielstand_austragen)(arena *a, const char *ordner, bool nur_pruefen);
/* PS4-Trophäen (NEU 1.9, neu geordnet in 2.1: F-116). Sonys Liste der PS4-Spiele (TRPUSER.DAT in /user/home/<Konto>/trophy/data/sce_trop/trophy.img) muss
 * genau die Spiele nennen, deren Fortschritt (trophy/data/NPWRxxxxx_xx) auf der PS5 liegt - sonst zeigt die PS5 "Laden nicht möglich"
 * (doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md). Das Original sind immer die Trophäen selbst; die Liste wird aus ihnen geschrieben, nie umgekehrt.
 *   "SITE PS4TR?" ohne Pfad -> 200 = Cleanup kann die Liste hier ändern, 502 = nicht
 *   "SITE PS4TR?" Ordner    -> 200 = jetzt möglich, 550 = nicht (Text sagt warum, z. B. Trophäen gerade geöffnet)
 *   "SITE PS4TR-ABGLEICH"   -> weg   = die genannten Spiele austragen, bevor der Kern ihren Fortschritt löscht
 *                              stand = die genannten Spiele: steht ihr Fortschritt da, kommen sie (mit dem Eintrag daraus) hinein, sonst heraus
 *                              alles = Reparieren: die ganze Liste aus den vorhandenen Trophäen neu schreiben (Liste "-")
 *                              Fehlt die Liste, wird sie angelegt. 550 = nichts geändert. "offen" = Spiele, deren Fortschritt nicht lesbar ist.
 *   "SITE PS4TR-LAGE?"      -> passt die Liste zu den Trophäen? Nur lesen
 * Test am PC: PS4TR=ok|ablehnen|belegt|fehler|regel, PS4TR_EINTRAG=<Hex>, PS4TR_LAGE=1,0,0. Die Simulation fragt echt und ändert nur auf dem Papier. */
extern antwort (*zugriff_ps4tr_pruefen)(arena *a, const char *ordner);
extern antwort (*zugriff_ps4tr_eintrag)(arena *a, const char *ordner);
extern antwort (*zugriff_ps4tr_abgleich)(arena *a, const char *konto, const char *modus, const char *liste);
extern antwort (*zugriff_ps4tr_lage)(arena *a, const char *konto);
/* NEU 1.9 (Prüfung 699 P1): sind die Trophäen dieses Kontos gerade geöffnet (Trophäen-Menü, PS4-Spiel)? Vor jedem Zurückholen von
 * Trophäen-Dateien - geöffnet heißt: nichts anfassen. Test am PC: PS4TR=belegt -> 550, sonst 200. */
extern antwort (*zugriff_ps4tr_frei)(arena *a, const char *konto);
/* NEU 1.9: Sichern und Wiederherstellen (kern/zugriff_sicherung.c) - wurzel: "" auf der PS5, Testbaum am PC */
antwort zugriff_sicherung_befehl(arena *a, const char *wurzel, const char *befehl, const char *pfad, bool besitzer);
/* NEU 1.9 (Härtetest .102 19.12.2026): beim Sichern eine Datei, die root nicht öffnen darf, einmal lesend als ihr Besitzer öffnen - gesetzt
 * von der Zugriffsschicht (zugriff_datei.c) nur während eines Sicherungs-Befehls; v = Pfad auf der Konsole, r = echter Pfad; -1 = nein */
extern _Thread_local int (*zugriff_sicherung_als_besitzer)(arena *a, const char *v, const char *r);
/* NEU 1.9 (Konsolentest .102 19.12.2026): beim Kopieren einer Datei (SICHERN-DATEI, ZURUECK-DATEI) nach jedem Stück (4 MB) gerufen, n = Byte
 * dieser Datei bisher; false = abbrechen (die halbe Kopie wird gelöscht, Antwort "550 abgebrochen"). Gesetzt vom Kern nur um den Befehl herum. */
extern _Thread_local bool (*zugriff_sicherung_weiter)(long long n);
struct stat;
/* NEU 1.9 (Härtetest .102 19.12.2026): beim Sichern die Angaben einer privaten Datei/eines privaten Ordners einmal als Besitzer
 * ansehen (lstat, nie über eine Verknüpfung) - sonst fehlten Dusklight, Parasite Eve & Co. 0 = ok, -2 = gibt es nicht, -1 = nicht lesbar */
extern _Thread_local int (*zugriff_sicherung_stat_als_besitzer)(arena *a, const char *v, const char *r, struct stat *st);
antwort zugriff_sicherung_sha(arena *a, const char *wurzel, const char *pfad);
bool zugriff_sicherung_ablage_ok(const char *p);    /* /mnt/usb<N>|ext<N>/PS5-Cleanup-Sicherung/... */
bool zugriff_sicherung_zurueck_ok(const char *p);   /* nur Datenbereiche, die gesichert werden */
bool zugriff_sicherung_db_ok(const char *art, const char *db);   /* nur Sonys Spielstand-Listen bzw. die Aufnahmen-Liste */
/* Sonys Listen (app/spielstand_db.c über app/plattform_ps5.c; im PC-Test direkt): sql = NULL -> Zeilen holen, sonst eintragen */
extern antwort (*zugriff_sicherung_db)(arena *a, const char *art, const char *db, const char *schluessel, const char *sql);
/* PKG-App über Sonys Installer neu installieren (app/plattform_ps5.c, nur Fassungen mit KERN_LOESCHEN); pkg = echter Pfad in der Sicherung */
extern antwort (*zugriff_pkg_installieren)(arena *a, const char *pkg, const char *kennung);
extern antwort (*zugriff_kachel_eintragen)(arena *a, const char *kennung);   /* NEU 1.9: nur PS5-Fassung, sonst NULL (502) */
bool zugriff_ps4tr_pfad(const char *p, char konto[9], char npwr[13]);   /* /user/home/<8 hex>/trophy/data/NPWRxxxxx_xx genau */
/* Aufnahme der Mediengalerie? /user/av_contents/(photo|video)/<App>/<Spiel>[/<Unterordner>]/<Datei> - nicht .meta/.dat */
bool zugriff_medium_pfad(const char *p);
/* Spielstand-Ordner /user/home/<8 Hex>/savedata[_prospero]/<Name>? Setzt (wenn nicht NULL) benutzer[9], *prospero, titel[65] */
bool zugriff_spielstand_pfad(const char *p, char *benutzer, bool *prospero, char *titel);
/* NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 4): ist /system_ex/app/<id> ein eigener Einhängepunkt? Nur lesen (statfs).
 * 1 = ja (*fstyp, *quelle gesetzt), 0 = nein, -1 = nicht feststellbar. NULL = gibt es nicht (PC, Windows) - dann wie bisher. */
extern int (*zugriff_einbindung)(arena *a, const char *id, const char **fstyp, const char **quelle);
/* NEU 1.0.6 (Freigabe da_Chris86 29.10.2026 21:23): eigenen Startordner /system_ex/app/PSCL00002 bei der Selbstentfernung
 * löschen (nur PS5, start/startordner.h). Rückgabe 1 = entfernt, 0 = nicht da, -1 = Fehler/fremd (*text). NULL = gibt es nicht. */
extern int (*zugriff_startordner_entfernen)(arena *a, bool nur_pruefen, const char **text);
/* NEU 1.0.6 (da_Chris86 29.10.2026 23:08): vollständige Selbstentfernung über den Hintergrundteil von ps5cleanup.elf.
 * Die Oberfläche übergibt den Auftrag (eigene Kachel über Sony + eigener Startordner); der Hintergrundteil bestätigt,
 * wartet auf das Ende der Oberfläche und entfernt beides danach. Rückgabe 1 = bestätigt übernommen, 0 = kein Hintergrundteil
 * erreichbar, -1 = abgelehnt/Fehler (*text). NULL = gibt es nicht (PC, Windows, Simulation) - dann wie bisher. */
extern int (*zugriff_selbst_uebergeben)(arena *a, bool kachel, bool startordner, bool m2_bleibt, const char **text);   /* m2_bleibt (NEU 2.1, Prüfung 816 P2-1): auf der M.2 wird nichts angefasst, auch keine eigenen Protokolle */
/* NEU 1.0.6: Diagnoseprotokoll (PS5: Kernel-Protokoll) - jeder Schritt der Selbstentfernung mit Grund, auch übersprungene.
 * Liegt außerhalb der zu löschenden Daten. NULL = keins. */
extern void (*zugriff_diagnose)(const char *text);
/* NEU 1.1.1 (Diagnose-Fassung für FW 13.x, nur lesen): prüft nach dem Ermitteln der Konsole Schritt für Schritt den Weg, den das Löschen
 * öffnet, und schreibt jeden Aufruf mit Rückgabewert, Carry-Flag und Fehlernummer ins Protokoll. Nur in der Fassung "diagnose" gesetzt. */
extern void (*zugriff_wegdiagnose)(void (*zeile)(void *c, const char *t), void *c);
/* NEU 1.7: zuletzt begonnener Ordner beim Lesen (nur Fehlersuche: "Nachschauen läuft seit ...") */
void zugriff_zuletzt(char *aus, size_t n);
/* NEU 2.0 (28.12.2026, GitHub #12 und 13 von 304 Rückmeldungen zu 1.9: über 60 s, meist "/mnt/usb0", 6 Minuten bei 109 Einträgen): welcher
 * Zugriff wie lange dauert. Gemessen wird nur im Faden, der zugriff_messen(true) gerufen hat (Nachschauen). Nur messen, ändert nichts. */
void zugriff_messen(bool an);                        /* true: neu beginnen, false: aufhören (die Werte bleiben stehen) */
bool zugriff_misst(void);                             /* NEU 2.0 (28.12.2026): misst dieser Faden? */
void zugriff_messen_mit(bool an);                    /* ein Leser-Faden misst mit, ohne neu zu beginnen */
double zugriff_mess_summe(void);                     /* Millisekunden in allen gemessenen Zugriffen */
/* NEU 2.1 (G1, #3668: ein USB-Ordner mit 10.883 Einträgen dauerte 43,9 s, 4.522: 8,0 s, 1.455: 0,6 s): auf exFAT durchsucht das System für jede einzelne
 * Nachfrage den ganzen Ordner - bei n Einträgen n-mal. an = während des Nachschauens sagt die Ordnerliste selbst, was Ordner und was Datei ist; die Größe
 * einer Datei wird erst nachgesehen, wenn sie jemand braucht (S_GR in sitzung.h). Nur große Ordner auf einem USB-Laufwerk; was das Dateisystem nicht sagt,
 * wird wie bisher einzeln nachgesehen. Vorher je Ordner eine Stichprobe (bis zu 8 Ordner und 8 Dateien): stimmt eine Art nicht, wird wieder alles einzeln
 * abgefragt und das steht im Protokoll (Prüfung 799). */
void zugriff_groessen_spaeter(bool an);
void zugriff_art_geprueft(bool stimmt);   /* Mitschnitt (Testfassung): jede Art, die das Dateisystem nannte, einzeln nachgeprüft */
void zugriff_pfad_kurz(const char *p, char *aus, size_t n);   /* NEU 2.1 */
bool zugriff_mess_zeile(int nr, char *aus, size_t n);   /* 0 = Übersicht, ab 1 = die längsten Zugriffe; false = keine weitere */
void zugriff_mess_jetzt(char *aus, size_t n);        /* der gerade laufende Zugriff, wenn er schon über 2 s dauert, sonst leer */
long zugriff_ordner_zahl(void);   /* NEU 1.8 (R1): wie viele Ordnerlisten bisher begonnen wurden - für die Wartezeile beim Nachschauen */
/* NEU 1.0.7 (da_Chris86 31.10.2026 17:00: Ausnahme für leere Einhängeordner von ShadowMount): /system_ex für die Dauer dieser
 * Sitzung beschreibbar machen (PS5: nur einmal pro Einschalten möglich; zurückgestellt wird am Ende). 1 = beschreibbar,
 * -2 = in dieser Sitzung nicht mehr möglich, -1 = Fehler (*text). NULL = gibt es nicht (PC, Windows, Simulation). */
extern int (*zugriff_system_ex_oeffnen)(arena *a, const char **text);
/* NEU 1.0.7 (Hänger 31.10.2026, da_Chris86: "entscheide du"): Sicherheitsbremse. Wird vor jeder Ordnerliste gefragt; true = der
 * Arbeitsspeicher wird knapp (PS5: Sonys freier Speicher unter 100 MB oder PS5 Cleanup selbst über 150 MB) -> sauber anhalten
 * (gleicher Weg wie Abbrechen). grund: Text fürs Protokoll. NULL = keine Bremse (PC-Tests, Windows). */
extern bool (*zugriff_speicher_knapp)(const char **grund);
extern volatile int zugriff_speicher_gebremst;          /* 1 = die Bremse hat ausgelöst (für die Meldung) */
extern const char *volatile zugriff_speicher_grund;
extern char zugriff_speicher_wo[320];                  /* NEU 1.6 (#866): wobei sie auslöste ("Ordnerliste /pfad", "Datei lesen /pfad" ...) */
/* Die Bremse greift nur in Fäden, in denen ein Anhalten sicher aufgefangen wird (Ablauf, Zählen im Hintergrund) - sonst wäre
 * ein Anhalten ohne Auffänger ein Absturz (PC-Test 31.10.2026). 1 = hier darf gebremst werden. */
extern _Thread_local int zugriff_bremse_hier;
/* NEU 1.5 (Codex 607): nur im Faden der Größenzählung gesetzt - das Lesen eines Ordners prüft damit alle 64 Einträge, ob es aufhören soll */
extern _Thread_local bool (*zugriff_abbruch_fn)(void *);
extern _Thread_local void *zugriff_abbruch_ctx;

/* NEU 1.0.9 (da_Chris86 08.11.2026 08:02/08:20, Playden & Co.): Programme legen Ordner an, in die nur sie selbst dürfen - root darf auf
 * der PS5 nicht hinein ("Root can't bypass permissions on the console", Playden). Scheitert ein Schritt daran, wiederholt zugriff_datei
 * ihn EINMAL als eingetragener Besitzer dessen, was den Weg versperrt - nur unter /user/data und auf M.2 / erweitertem Speicher
 * außerhalb von <Laufwerk>/user, nie für root, nie über eine Verknüpfung (Einzelheiten: zugriff_datei.c, "Besitzer-Wechsel").
 * zugriff_als_besitzer: tu(c) als Benutzer uid ausführen und dessen Ergebnis liefern; dfd/name = das, was den Weg versperrt (name NULL =
 * dfd selbst). false = kein Wechsel möglich (dann ist nichts passiert). PS5: seteuid und sofort zurück (app/plattform_ps5.c). NULL = gibt
 * es nicht (PC, Simulation ohne PS5) - dann wie bisher: nicht lesbar = geschützt, nie gelöscht.
 * zugriff_rechte_kaputt: das Zurückwechseln ging nicht - ab da verändert die Zugriffsschicht nichts mehr und der Kern hört auf.
 * Befehle über z->befehl (alle ohne Pfad):
 *   "SITE PRIVAT?"        -> 200 = der Wechsel ist eingerichtet, 502 = nicht
 *   "SITE PRIVAT-LISTE?"  -> 200, erste Zeile "200 <Anzahl> <nicht aufgezählt>", dann je Ort "<L|W> <Benutzer> <Schritte> <Pfad>"
 *                            (L = als Besitzer gelesen, W = als Besitzer gelöscht, Pfad = Ziel des Löschbefehls) seit "SITE PRIVAT-NEU"
 *   "SITE PRIVAT-NEU"     -> Liste leeren (Beginn einer Suche), 200
 * Der Wechsel gilt auf der PS5 für den ganzen Prozess: Datei-Arbeit außerhalb der Zugriffsschicht, die nicht hineinfallen darf (Bilder der
 * Oberfläche, Protokoll-Dateien), nimmt dieselbe Sperre: sperren/frei (wartet) bzw. versuchen (false = gerade läuft ein Wechsel). */
extern bool (*zugriff_als_besitzer)(int dfd, const char *name, unsigned uid, bool (*tu)(void *c), void *c);
extern volatile bool zugriff_rechte_kaputt;
extern volatile bool zugriff_sony_ordner_gewaehlt;   /* NEU 2.1 (F-108): der Spielordner unter /user/app gehört zum gewählten Eintrag */
/* NEU 1.0.10 (da_Chris86 10.11.2026 17:30: Nutzerdaten, Spielstände und gemeinsam genutzte Ordner schützen; aus dem Entwurf 1.0.9):
 * gewechselt wird nur im Ordner eines BEKANNTEN Programms (Playden, ProsperoStore ...). name = der Ordner des Programms (/user/data/<name>,
 * /user/data/homebrew/<name>, /mnt/extN/<name>, /mnt/extN/homebrew/<name>). Setzt der Kern (kern_neu: kern_ordner_bekannt). NULL = nie
 * wechseln - unbekannte Ordner bleiben wie bis 1.0.9 geschützt. */
extern bool (*zugriff_besitzer_bekannt)(const char *name);
void zugriff_wechsel_sperren(void);
bool zugriff_wechsel_versuchen(void);
void zugriff_wechsel_frei(void);

/* NEU 1.0.10 (da_Chris86 12.11.2026 15:12-15:27): Playden beim Löschen eines seiner Spiele sauber beenden und das Spiel danach genau so aus
 * seinen Listen austragen, wie Playdens eigenes "Uninstall" es tut (Quellcode leolobato/playden-ps5). Befehle über z->befehl:
 *   "SITE PLAYDEN?"          ohne Pfad -> 200 = Playden läuft (seine Webseite auf 127.0.0.1:7031-7039 antwortet), 250 = keine Antwort,
 *                                         502 = nicht feststellbar (kein Netz-Zugang: PC, Simulation ohne PS5)
 *   "SITE PLAYDEN-ENDE"      ohne Pfad -> Playdens eigener Befehl "beenden" (POST /api/quit), dann warten, bis keine Antwort mehr kommt;
 *                                         200 = beendet, sonst nicht (Text sagt warum)
 *   "SITE PLAYDEN-AUSTRAGEN" Kennung   -> das Spiel FAKE78xxx aus /data/playden/runtime-state/installs.json (Eintrag und Reservierung) und aus
 *                                         /data/playden-games/.playden-games (seine Zeile) austragen - nur genau diese Einträge, alles andere
 *                                         Byte für Byte gleich, vorher und nachher geprüft wie Playden selbst liest; als Besitzer der Dateien
 *                                         geschrieben (neue Datei daneben, dann in einem Schritt getauscht). 200 = ausgetragen, sonst nichts geändert.
 *   "SITE PLAYDEN-PRUEFEN"   Kennung   -> NEU 1.0.10 (PS5-Test 12.11.2026 19:49): alles wie AUSTRAGEN - lassen sich beide Listen lesen, ist der
 *                                         Eintrag eindeutig und ohne laufende Arbeit? Seit 22:40 (Fallout-Test) wird jede Liste, die das Austragen
 *                                         ändern würde, mit ihrem BISHERIGEN Inhalt auf genau demselben Weg neu geschrieben - so ist das Schreiben
 *                                         selbst vor dem Löschen bewiesen, inhaltlich ändert sich nichts. 200 = austragbar, 226 = steht in keiner
 *                                         Liste, sonst nicht (Text sagt warum). Vor dem Löschen eines Playden-Spiels: geht es nicht, bleibt das
 *                                         ganze Spiel unverändert.
 *   "SITE PLAYDEN-PRUEFEN?"  Kennung   -> wie PRUEFEN, aber ohne zu schreiben (nur die Bedingungen) - für den Testmodus.
 *   Lesen, Prüfen und Schreiben gehen seit 1.0.10 denselben Weg wie das Nachschauen (über den Pfad, in einem Durchgang als derselbe Benutzer).
 * Die Simulation gibt "SITE PLAYDEN?" und "SITE PLAYDEN-PROBE" weiter, "SITE PLAYDEN-PRUEFEN" als "SITE PLAYDEN-PRUEFEN?" (ändern nichts). Test am PC: PLAYDEN_WEB=laeuft|zu|bleibt (bleibt: beenden klappt nicht). */
extern int (*zugriff_playden)(arena *a, bool beenden, const char **text);
/* NEU 1.0.10 (Codex-Prüfung 163): "SITE LAEUFT?" Kennung - läuft dieses Spiel gerade (Sandbox eingehängt)? "SITE PS4MOUNT?" - läuft ps4mount?
 * 200 = ja, 250 = nein, 502 = nicht feststellbar. Test am PC: LAEUFT=<Kennung,...>, PS4MOUNT=laeuft|aus. PS5: app/plattform_ps5.c. */
/* NEU 2.0 (28.12.2026): welche dieser Titel ("CUSA00003,PPSA01234") sind gerade offen, auch im Hintergrund? aus: dieselbe Form. Anzahl, -1 = nicht
 * feststellbar. Aus der Liste der laufenden Programme - eine hängengebliebene Einbindung (titel_laeuft) zählt nicht. Nur lesen */
extern int (*zugriff_titel_offen)(const char *liste, char *aus, size_t max);
extern int (*zugriff_titel_laeuft)(const char *id);   /* 1 = läuft, 0 = nein, -1 = nicht feststellbar */
/* NEU 1.4 (Rückmeldungen #260 und #276, 27.11.2026): wird etwas aus diesem Pfad (oder darunter) gerade irgendwo eingebunden, oder liegt darin ein
 * Einhängepunkt? Beide Schreibweisen /user/data/... und /data/... Nur lesen. 1 = ja (*wo = Einhängepunkt), 0 = nein, -1 = nicht feststellbar.
 * NULL (PC-Vorschau, Tests ohne eigene Antwort) zählt wie -1 - dann bleibt alles so geschützt wie bisher. */
struct cJSON; bool zugriff_playden_schluessel_gut(const char *s); const char *zugriff_playden_schluessel(arena *a, const struct cJSON *e);   /* NEU 2.1 (F-131): Schlüssel eines Spiels in Playdens Spieleliste (aus seinem Eintrag in installs.json), NULL = unbekannt */
extern int (*zugriff_quelle_eingebunden)(arena *a, const char *pfad, const char **wo);
/* NEU 1.4 (Codex-Prüfung 561): der Vergleich für EINEN Eintrag der Einhängeliste (Quelle von, Einhängepunkt nach) - am PC prüfbar. 1 = berührt pfad:
 * die Quelle oder der Einhängepunkt liegt in pfad, oder pfad liegt in einer eingebundenen Quelle unter /user/data/<Programm> (ganze Bereiche wie
 * /user/data selbst - Sandbox einer App - zählen nicht). /data/... gilt wie /user/data/... 0 = nein, -1 = Pfad zu lang. */
int zugriff_einbindung_trifft(const char *von, const char *nach, const char *pfad);
extern int (*zugriff_prog_laeuft)(const char *name);   /* NEU 1.4: 1 = ein nachgeladenes Programm mit diesem Namensanfang läuft, 0 = sicher keins (auch kein namenloses, eben gestartetes), -1 = nicht feststellbar */
extern int (*zugriff_port_belegt)(int port);          /* 1 = 127.0.0.1:port nimmt an, 0 = abgewiesen, -1 = nicht feststellbar */   /* PS5: 1 = läuft / beendet, 0 = keine Antwort / nicht beendet, -1 = Fehler */

/* ---------------------------------------------------------------- Simulation */
zugriff *zugriff_sim(zugriff *lesen);
/* Buch der Simulation: jede Zeile "DELE /pfad", "RMD /pfad", "RMDA /pfad",
 * "SITE CHMOD 777 /pfad", "STOR /pfad" in der Reihenfolge, in der sie kamen */
const sliste *zugriff_sim_buch(zugriff *sim);

/* ---------------------------------------------------------------- Mitschnitt (NEU 1.0.8, Arbeitsplan 2.7, zugriff_mitschnitt.c) */
/* legt sich um innen und schreibt jede Frage samt Antwort als Textzeile(n) über schreib() mit (aus jedem Faden, nie gleichzeitig).
 * Verändert selbst nichts. Nur die Test-Fassung (MITSCHNITT) benutzt ihn. */
zugriff *zugriff_mitschnitt(zugriff *innen, void (*schreib)(void *c, const char *zeilen), void *c);
const unsigned char *mitschnitt_ohne_konten(arena *a, const char *pfad, const unsigned char *d, size_t n);   /* inhalt.json ohne Namen und Account-IDs, gleich lang */
/* vor und nach dem Entfernen einer Kachel ruft der Mitschnitt das auf (z. B. Zeilen der Datenbanken zu dieser Kennung); NULL = nichts */
extern void (*zugriff_mitschnitt_zustand)(const char *id, bool nachher, void (*zeile)(const char *t));
/* eine eigene Zeile im Format des Mitschnitts: typ 'I' (Hinweis) oder 'P' (Protokoll) mit t1, 'D' (appinfo.db) mit t1..t3 */
const char *zugriff_mitschnitt_zeile(arena *a, char typ, const char *t1, const char *t2, const char *t3);
/* PC-Nachbau: beantwortet die Fragen aus einem Mitschnitt (suche_nr > 0: nur die n-te Suche). Verändert nie etwas. NULL = *fehler */
zugriff *zugriff_wiedergabe(const char *datei, int suche_nr, const char **fehler);
int zugriff_wiedergabe_fehlend(zugriff *z, const sliste **welche);      /* Fragen, die nicht im Mitschnitt standen */
int zugriff_wiedergabe_kaputt(zugriff *z, const sliste **welche);       /* unvollständige oder kaputte Datensätze (nicht verwendet) */
const sliste *zugriff_wiedergabe_info(zugriff *z);                      /* die Hinweise (I) */
void zugriff_wiedergabe_appinfo(zugriff *z, void (*zeile)(void *c, const char *titel, const char *feld, const char *wert), void *c);

#endif
