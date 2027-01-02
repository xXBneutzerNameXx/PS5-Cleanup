/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * plattform.h - was die Oberfläche von der Konsole braucht. Auf der PS5:
 * plattform_ps5.c, für die Vorschau am PC: plattform_pc.c.
 */
#ifndef APP_PLATTFORM_H
#define APP_PLATTFORM_H
#include <stdbool.h>
#include "../kern/zugriff.h"

typedef struct {
    char modell[64];        /* "" = unbekannt */
    char firmware[32];      /* "" = unbekannt */
    bool ddd_bekannt;       /* Laufwerks-Kopplung abgefragt? */
    int  ddd;               /* Statuswert 0..6, -1 = nicht auslesbar */
    int  modell_weg;        /* NEU 1.5: woher die Modellnummer stammt - 0 Sony (sceKernelGetHwModelName), 1 sysctl machdep.icc.hw_model */
    char produkt[12];       /* NEU 1.5: nur wenn keine gültige Nummer da ist - Produktcode aus der IDPS (Byte 4-7, Hex), gleich für alle Konsolen eines Typs */
    char modell_sony[64];   /* NEU 1.5: was Sony zuerst gemeldet hat, wenn ein anderer Weg nötig war (z. B. "CFI-ZDD1 AF") */
    char start_diag[240];   /* NEU 1.9 (Prüfung 732 C1.6, Firmware 14.xx): Rechte und Rohwerte beim Start - eine Zeile fürs Protokoll, "" = keine */
} konsole_info;

void plattform_start(void);                     /* vor SDL_Init */
void plattform_ende(void);                      /* zurück zum Home-Menü */
void plattform_wach_halten(const char *wer);    /* NEU 1.9: Konsole wach halten (PS5: sceSystemServicePowerTick), wie ein laufendes Video */
void plattform_konsole(konsole_info *k);        /* nur lesen */
bool plattform_englisch(void);                  /* Systemsprache nicht Deutsch */
const char *plattform_sprache_kuerzel(void);    /* NEU 1.4: Systemsprache als Kürzel ohne Land ("fr", "pt", "zh-hant"), "" = unbekannt */
/* NEU 1.4 (23.11.2026, "mehr Sprachen"): Sonys Sprachnummern (SCE_SYSTEM_SERVICE_PARAM_ID_LANG) als Kürzel - nur die Sprache, keine Region
 * (Portugiesisch Portugal/Brasilien beide "pt", Englisch USA/GB beide "en"); Chinesisch nach Schrift. Unbekannte Nummer -> "". */
static inline const char *ps5_sprache_kuerzel(int v)
{
    static const char *const K[] = { "ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko", "zh-hant", "zh-hans", "fi", "sv", "da",
                                     "no", "pl", "pt", "en", "tr", "es", "ar", "fr", "cs", "hu", "el", "ro", "th", "vi", "id" };
    return v >= 0 && v < (int)(sizeof K / sizeof K[0]) ? K[v] : "";
}
const char *plattform_eigener_ort(void);        /* Ordner, aus dem PS5 Cleanup gestartet wurde ("" = unbekannt) */
/* NEU 1.3 (Update-Probe 1.1 -> 1.2, da_Chris86 18.11.2026): Ordner, in denen "Update holen" die alte Programmdatei auch ohne Nachschauen
 * sucht (nur oberste Ebene, nur lesen - app/upd_suche.c). PS5: USB-Laufwerke, /data und der Startordner. PC-Vorschau: VORSCHAU_UPD_ORTE
 * (Ordner durch ":" getrennt), sonst keine. Rückgabe: Anzahl (höchstens max). */
int plattform_upd_suchorte(const char **o, int max);
zugriff *plattform_zugriff(void);               /* NEU für jede Suche: Simulation über das Dateisystem (nur lesen) */
const char *plattform_name(void);               /* "PS5" oder "PC-Vorschau" */
/* NEU 1.0.6 (da_Chris86 28.10.2026 23:19): Neustart nach der Bereinigung. true = Auftrag angenommen.
 * Nur im Release-Bau wirksam - die Simulation ruft ihn nie auf. */
bool plattform_neustart(void);
/* NEU 1.9 (da_Chris86 17.12.2026: "die ELF und die App müssen und sollen die gleiche Funktion haben"): die App PS5 Cleanup (Kachel PSCL00001)
 * öffnen bzw. nach vorne holen - für Sonys Löschdienst (Bilder und Videos), der nur in einer App geht. Sony-Rückgabe (>= 0 ok), < 0 Fehler */
int plattform_app_oeffnen(void);
/* NEU 2.0 (27.12.2026): Prozess-Nummer der laufenden App PS5 Cleanup (Kachel PSCL00001 oder Oberfläche der ELF PSCL00002); 0 = läuft nicht,
 * -1 = nicht feststellbar. Im Ruhemodus bleibt der Prozess stehen (> 0) */
int plattform_app_prozess(void);
/* NEU 2.0 (Wächter-Fund #3122): Rückgabe je Versuch (PSCL00001, PSCL00002), 1 = nicht versucht - fürs Protokoll */
extern int plattform_app_codes[2];
/* NEU 1.0.6: Kachel + Startordner entfernt der Hintergrundteil - er übernimmt auch den Neustart (erst nach der Entfernung).
 * true = bestätigt übernommen (dann beendet sich die Oberfläche nur), false = nicht übernommen */
bool plattform_neustart_uebergeben(void);
int  plattform_startbericht(char *aus, size_t max);
bool plattform_elf_starten(const char *daten, size_t n, char *grund, size_t gn);   /* NEU 1.6: geprüfte neue ELF dem ELF-Loader des Jailbreaks geben (127.0.0.1:9021) - false = geht hier nicht / Fehler (grund) */   /* NEU 1.6 (Fundament): was der Startteil beim Start verändert hat (Zeilen mit \n), 0 = nichts */
/* NEU 1.0.6 Fix (30.10.2026, Absturz auf FW 13.60 ohne jede Meldung): ab jetzt meldet sich jeder Absturz (Speicherfehler, kein
 * Arbeitsspeicher, unbehandelter Fehler) als Benachrichtigung und im Kernel-Protokoll - mit Schritt, Grund und Speicherverbrauch. */
void plattform_absturzmelder(const char *name);

/* NEU 1.0.7 (Plan 1.0.7, Punkt 2): ○ Beenden am Ende - Hinweis "bei Gelegenheit neu starten" als Benachrichtigung.
 * art: seit 02.11.2026 nur noch 1 (kein Ausschalten, kein Datenbank-Neuaufbau mehr).
 * hinweis_uebergeben: der Hintergrundteil hängt den Hinweis an seine Abschlussmeldung ("PS5 Cleanup wurde entfernt.") an.
 * melden: Benachrichtigung sofort (wenn nichts übergeben ist). */
bool plattform_hinweis_uebergeben(int art, bool englisch);
void plattform_melden(const char *text);
/* NEU 1.0.7 (Infoleiste "Speicher frei"): freier und gesamter Platz eines Speicherorts (ORT_* aus kern.h).
 * false = nicht angeschlossen oder nicht lesbar. Nur lesen. */
bool plattform_speicher(int ort, long long *frei, long long *gesamt);
/* NEU 2.1 (F-126): legt gerade ein anderes Programm einen Ordner über /user/app? true = ja, "von" nennt den Ordner. Nur lesen */
bool plattform_spiele_verdeckt(char *von, size_t n);
/* NEU 1.0.10 (da_Chris86 14.11.2026 08:25): laufende Programme als Textzeilen "Nummer Eltern Benutzer Name Pfad" (nur lesen).
 * Rückgabe: Anzahl, -1 = nicht möglich (PC), -2 - Anzahl = gekürzt (Platz reichte nicht) */
int plattform_prozessliste(char *aus, size_t max);
/* NEU 1.0.10 (da_Chris86 14.11.2026 08:25: "Alle Programme, Apps, die im Hintergrund laufen, die werden geschlossen. Bis auf PS5 Cleanup."):
 * nachgeladene Programme (nicht von Sony) vor dem Löschen beenden - sonst legen sie ihre Ordner sofort wieder an (pbc-engine2.elf).
 * Laufen bleiben: Sonys Programme, der Jailbreak selbst, nanoDNS (da_Chris86 08:51), ShadowMount (eigener Ablauf) und PS5 Cleanup.
 * aus: je Programm eine Zeile "Zustand Fehler Name" - Zustand 0 = geschlossen, 1 = nicht geschlossen (Fehler = errno), 2 = läuft noch,
 * 3 = payload.elf nicht angefasst (der eigene Hintergrundteil heißt genauso und hat sich nicht gemeldet).
 * Rückgabe: Anzahl geschlossen, -1 = laufende Programme nicht feststellbar, -2 = hier nicht vorhanden (PC) */
int plattform_fremde_schliessen(char *aus, size_t max, void (*warte)(const char *name, int sek));   /* warte (NEU 2.1, F-132): dauert es länger - welches Programm, wie viele Sekunden */
/* NEU 1.8 (Arbeitsplan Punkt 2, "Device busy"): läuft ein Spiel oder eine App, deren Kennung in liste steht ("PPSA52005,CUSA00433"), wird
 * sie beendet (wie beim Schließen über die PS-Taste). aus: je Zeile "<Kennung> <0 beendet|1 Fehler|2 läuft noch> <Code>".
 * Rückgabe: Anzahl beendet, -1 Liste der Programme nicht lesbar, -2 hier nicht vorhanden (PC). PS5 Cleanup selbst nie. */
int plattform_titel_beenden(const char *liste, void (*warte)(const char *kenn, int sek), char *aus, size_t max);   /* warte: ab 2 s jede Sekunde (NEU 2.0) */
int plattform_titel_offen(const char *liste, char *aus, size_t max);   /* NEU 2.0 (28.12.2026): nur nachsehen, welche davon offen sind ("CUSA00003,PPSA01234"); Anzahl, -1 = nicht lesbar */
/* NEU 1.3 (21.11.2026, Rückmeldung): Namen der nachgeladenen Programme, die gerade laufen ("nanodns,pldmgr" - klein, ohne .elf, ohne PS5
 * Cleanup), höchstens 20. Nur lesen. Anzahl, -1 = nicht abfragbar */
int plattform_hintergrund(char *aus, size_t max);
void plattform_schliessen_auch(const char *liste);   /* NEU 1.0.10 (da_Chris86 14.11.2026 12:18): Namen (pldmgr, zftpd), die beim nächsten Schließen ausnahmsweise mit beendet werden */
/* Codex-Prüfung 91: beim USB-Laufwerk (ORT_USB_LAUFWERK) zählen alle angeschlossenen zusammen (/mnt/usb0 bis /mnt/usb7) - wie die Funde;
 * plattform_usb_anzahl sagt, wie viele es sind (für "USB-Laufwerke (2)") */
int plattform_usb_anzahl(void);
int plattform_usb_kennung(void);   /* Prüfung 776 P3-5: ändert sich, sobald ein USB-Laufwerk dazukommt, geht oder getauscht wird; 0 = keins */
/* NEU 1.0.7 (da_Chris86 31.10.2026 19:27/19:28): Protokoll als Datei.
 * protokoll_ordner(nr): Ordner für das Protokoll, wenn der USB-Stick fehlt, voll oder nicht beschreibbar ist (da_Chris86 02.11.2026
 *   16:57/17:23): nr 0 = interne Platte /data/PS5-Cleanup-Protokolle, nr 1 = M.2 /mnt/ext1/PS5-Cleanup-Protokolle (nur wenn die
 *   interne Platte voll ist). Jeder Lauf eine eigene Datei wie auf dem Stick, bleibt nach der Selbstentfernung. Die echte Fassung legt
 *   den Ordner bei Bedarf an. NULL = geht nicht (nicht eingehängt, voll, kein Ordner).
 * frei_bytes: freier Platz an einem Ort in Byte, -1 = nicht lesbar (nur lesen).
 * stick_ordner: Wurzel eines angesteckten USB-Sticks (/mnt/usbN), NULL = keiner.
 * protokoll_zeile: jede Zeile zusätzlich ins Kernel-Protokoll (für Tests).
 * protokoll_stick_setzen: Protokoll-Datei (Stick oder intern) - der Hintergrundteil hängt bei der Selbstentfernung seine Schlusszeilen an. */
#define PLATTFORM_PROT_MIN_FREI (2LL * 1024 * 1024)   /* weniger frei = voll (für das Protokoll) */
const char *plattform_protokoll_ordner(int nr);
long long plattform_frei_bytes(const char *pfad);
const char *plattform_stick_ordner(void);
void plattform_protokoll_zeile(const char *t);
void plattform_protokoll_stick_setzen(const char *pfad);
/* NEU 1.0.8 (Arbeitsplan 2.7): nur die Test-Fassung (MITSCHNITT) - Ordner PS5-Cleanup-Test auf dem USB-Laufwerk (sonst /data/PS5-Cleanup-Test)
 * für Mitschnitt und Bildschirmbilder, wird bei Bedarf angelegt. NULL = geht nicht. In den anderen Fassungen gibt es die Funktion nicht. */
const char *plattform_test_ordner(void);
/* NEU 1.0.7 (Punkt 2): Ordner mit app.db/appinfo.db (PS5: /system_data/priv/mms), NULL = keiner (nur lesen) */
const char *plattform_db_ordner(void);
/* NEU 1.0.7 (PS5-Test 02.11.2026, GTA V / Red Dead Redemption 2): Sonys appinfo.db NUR LESEN und dem Kern jede Zeile
 * INSTALL_DIR_SAVEDATA / SERVICE_ID_ADDCONT_ADD_<n> melden (Zuordnung von Resten, kaputte Zusatzinhalt-Angaben). Setzt app.c als
 * K->appinfo_lesen. NEU 1.0.8 (PS5-Test 07.11.2026): dazu Sonys Spielstand-Liste (savedata.db je Benutzer, PC: VORSCHAU_SAVEDATA) -
 * je Spielstand eine Zeile mit dem Feld SPIELSTAND_TITEL (siehe kern.h). Über denselben Weg landen die Zeilen auch im Mitschnitt. */
struct kern;
void plattform_appinfo_lesen(struct kern *k, void (*zeile)(struct kern *k, const char *titel, const char *feld, const char *wert));
/* NEU 1.0.7 (Punkt 3): Zeilen der Plattform (z. B. jeder Schritt einer Sony-Deinstallation) ins Protokoll der Oberfläche.
 * Setzt app.c; darf aus jedem Faden gerufen werden. NULL = nur Kernel-Protokoll. */
extern void (*plattform_meldung)(const char *t);
/* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: bei 86 % stand die Anzeige minutenlang still, "macht nichts weiter"): wartet die
 * Deinstallation gerade darauf, dass Sony eine Kachel austrägt? Ende als time(NULL)-Sekunden, 0 = wartet nicht; Versuch 1 bis 3.
 * Setzt plattform_ps5.c, liest die Oberfläche (nur Anzeige). */
extern volatile long plattform_sony_warte_ende;
extern volatile int plattform_sony_versuch;
/* NEU 1.0.9 (Update-Hinweis, da_Chris86 08.11.2026: bei jedem Start): fragt GitHub nach der neuesten veröffentlichten Version von
 * PS5 Cleanup. Nur lesen: GET https://api.github.com/repos/xXBneutzerNameXx/PS5-Cleanup/releases/latest - gesendet wird nur die Anfrage
 * selbst (mit "PS5-Cleanup/<eigene>" als Programmname). Wartet auf die Antwort (höchstens etwa 25 s), darum nur aus einem eigenen Faden.
 * true = Versionsangabe bekommen (tag, z. B. "v1.0.9", ungeprüft); false = keine (grund sagt warum, z. B. kein Netz).
 * PC-Vorschau: fragt nie im Netz, die Antwort kommt aus VORSCHAU_NEUESTE. */
bool plattform_neueste_version(const char *eigene, char *tag, size_t n, char *grund, size_t gn);
/* NEU 1.3 (da_Chris86 20.11.2026: "Bekommt der Nutzer eine Info, was neu ist?"): der Text der Release-Notes (Feld "body") aus der
 * letzten Antwort von plattform_neueste_version - höchstens n - 1 Bytes, "" = keiner. Nur aus dem Faden der Update-Prüfung rufen.
 * PC-Vorschau: der Inhalt der Datei VORSCHAU_NEUESTE_TEXT. */
void plattform_neueste_text(char *aus, size_t n);
/* NEU 1.1: HTTPS mit Sonys HTTP-Bibliothek (wie oben). plattform_senden: POST (Formular-Daten), true nur bei Antwort 200.
 * plattform_holen: GET, Antwort in *daten (malloc, mit 0 am Ende), true nur bei Antwort 200 über eine geprüfte Verbindung (Codex-Prüfung 339:
 * ohne Zertifikatsprüfung false). plattform_erreichbar: true, sobald irgendeine
 * HTTP-Antwort kommt (Internet-Prüfung). Alle warten auf die Antwort - nur aus einem eigenen Faden.
 * PC-Vorschau: VORSCHAU_NETZ=1 tut so, als ginge es (senden/erreichbar); holen liest VORSCHAU_HOLEN (Datei). */
bool plattform_senden(const char *url, const char *eigene, const char *koerper, size_t len, char *grund, size_t gn);
extern int plattform_rm_nummer;   /* NEU 1.5 (Arbeitsplan Punkt 20): Nummer der zuletzt gesendeten Rückmeldung laut Rückmeldeseite, 0 = unbekannt */
bool plattform_holen(const char *url, const char *eigene, const char *accept, char **daten, size_t *len, size_t max, char *grund, size_t gn);
bool plattform_erreichbar(const char *url, const char *eigene, char *grund, size_t gn);
/* NEU 1.1 (PS5-Test 17.11.2026): nur die Adresse des Rechners einer URL nachschlagen und merken - damit eine spätere Verbindung auch dann
 * klappt, wenn die Namensauflösung inzwischen weg ist (z. B. nanoDNS mit gelöscht). Wartet - nur aus einem eigenen Faden. PC: tut nichts. */
void plattform_name_merken(const char *url);
/* NEU 1.1 (da_Chris86 15.11.2026, "Update holen"): die geprüfte neue Programmdatei ablegen - erst als Zwischendatei im Ordner, dann unter
 * ihrem Namen; ersetzen = danach die alte (alt) löschen bzw. überschreiben. Geht etwas schief, bleibt die alte unverändert. Nur in der
 * löschenden Fassung; die Testfassungen schreiben nichts (true mit Hinweis in grund).
 * NEU 1.1 (PS5-Test 15.11.2026: fünfmal "zusätzlich ablegen" gab _2 bis _5): ziel = der Pfad, unter dem die neue Version wirklich liegt;
 * liegt genau dieselbe Datei schon dort (Name oder _2.._9), wird nichts doppelt geschrieben (*schon_da = true). */
/* NEU 1.3: *alt_geloescht = true nur, wenn die alte Datei bei "ersetzen" wirklich gelöscht wurde - die Meldung danach stützt sich darauf
 * (Testfassungen und PC-Vorschau löschen nie: false). */
bool plattform_update_ablegen(const char *ordner, const char *name, const char *daten, size_t len, const char *alt, bool ersetzen,
                             char *ziel, size_t zn, bool *schon_da, bool *alt_geloescht, char *grund, size_t gn);
/* NEU 1.5 (Arbeitsplan Punkt 7): eine ältere eigene Programmdatei in der App entfernen - nur /data/homebrew/PSCL00001/ps5cleanup*.elf
 * (normale Datei, keine Verknüpfung, kein Unterordner). Ob sie älter und unsere ist, prüft der Aufrufer (app_elf_nachlegen). 0 = weg, sonst errno */
int plattform_app_alte_elf_weg(const char *pfad);

/* NEU 1.3 (Hintergrundbetrieb, Plan S5): Bilder und Videos löscht Sonys Dienst (sceContentDeleteByPath) nur in einer App - nicht im
 * Hintergrundprogramm. Der Hintergrund gibt den Aufruf darum an die TV-App:
 * plattform_md_bereit: ist eine TV-App da, die ihn ausführen kann? (sonst grund)
 * plattform_md_auftrag: 1 = die TV-App hat geantwortet (*e = Sonys Rückgabe, 0 = angenommen), 0 = nicht abgegeben (keine TV-App, grund),
 *                       2 = abgegeben, aber keine Antwort (Sony hat es vielleicht schon angenommen). Wartet - nur aus dem Arbeitsfaden.
 * plattform_md_ausfuehren (TV-App): ruft Sonys Dienst; Rückgabe wie Sony, -1 = nicht verfügbar (grund). */
extern bool (*plattform_md_bereit)(char *grund, size_t gn);
extern int (*plattform_md_auftrag)(const char *db, int *e, char *grund, size_t gn);
int plattform_md_ausfuehren(const char *db, char *grund, size_t gn);
/* NEU 1.4: die App mit eigener Kachel (PSCL00001) - Stand beim Hintergrundteil der ELF erfragen (Zeile "PS5CLEANUP-APP da=.. aktuell=.. helfer=..
 * modus=.. auftrag=.. ok=..", danach Text; -1 = keine Antwort). 1.7: "Als App installieren" entfernt (auftrag/ok sind immer 0) */
int plattform_app_stand(char *aus, size_t n);

#ifdef GPU   /* NEU 2.0: Grafikchip - PC: plattform_pc_gpu.c (ohne Bildschirm), PS5-App: ps5app */
bool plattform_gpu_start(void);      /* GL-Kontext anlegen und aktiv machen */
float plattform_gpu_skala(void);     /* Zielgröße / 1920 (2 = 4K) */
void plattform_gpu_zeigen(void);     /* fertiges Bild auf den Bildschirm */
#endif
#endif
