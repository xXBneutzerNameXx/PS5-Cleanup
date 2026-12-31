/* PS5 Cleanup 1.4 - die App mit eigener Kachel (native App PSCL00001) installieren, erkennen, entfernen
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * NEU 1.4 (da_Chris86 22.11.2026 21:10): Die ELF bringt die App mit. "Als App installieren" (Optionen) legt sie nach
 * /data/homebrew/PSCL00001 (eboot.bin, sce_module/libc.prx, sce_sys/param.json + icon0.png, Markierung) und setzt das Start-Recht.
 * Die Kachel trägt ShadowMount bzw. kstuff selbst ein (beide schauen in /data/homebrew nach) - darum geht Installieren nur, wenn
 * eines der beiden läuft. Die bisherige Web-Kachel PSCL00001 entfernt PS5 Cleanup vorher (gleiche Kennung - es gibt immer nur
 * eine Kachel "PS5 Cleanup"). Ist die App da und läuft kstuff/ShadowMount, startet die ELF nur den Hintergrund (ohne Bild) - die
 * Kachel öffnet die App. Sonst läuft alles wie in 1.3 (Rettungsanker).
 * Angefasst werden nur die eigenen Dateien in /data/homebrew/PSCL00001 (Markierung + feste Namen) - nie etwas anderes.
 */
#pragma once
#include <stddef.h>

#ifndef SO_WURZEL
#define SO_WURZEL   ""            /* nur der PC-Test setzt hier einen Testordner davor (test/start) */
#endif
#define APP_ID      "PSCL00001"
#define APP_ORDNER  SO_WURZEL "/data/homebrew/" APP_ID

/* 1 = der Ordner trägt unsere Markierung (auch wenn Dateien fehlen) */
int app_version_vgl(char *app_v, size_t n);   /* NEU 1.5: 1 diese ELF neuer als die App, 0 gleich, -1 App neuer, -2 keine eigene App */
int app_ordner_da(void);     /* NEU 1.4 (Codex-Prüfung 529): liegt unter /data/homebrew/PSCL00001 irgendetwas? */
/* 1 = die App ist da (Ordner mit unserer Markierung, eboot.bin, libc.prx und param.json) */
int app_ist_da(void);
/* NEU 1.4 (PS5-Test 23.11.2026, nur kstuff mit .kstuff_noautomount: keine Kachel): 1 = die Kachel der App ist eingetragen
 * (/user/app/PSCL00001 verweist auf unseren Ordner - mount.lnk - oder trägt unsere Kennung in seiner param.json) */
int app_kachel_eingetragen(void);
/* 1 = die App ist da und genau die Fassung, die diese ELF mitbringt */
int app_ist_aktuell(void);
/* läuft kstuff oder ShadowMount? 1 = ja (Name in name), 0 = nein, -1 = Prozessliste nicht lesbar */
int app_helfer(char *name, size_t n);
/* NEU 1.9: Sekunden seit dem Start von kstuff, -1 = läuft nicht oder nicht feststellbar */
int app_kstuff_alter(void);
/* Prozess der laufenden App (Programm aus .../PSCL00001/eboot.bin), -1 = keiner, -2 = nicht feststellbar */
int app_prozess(void);
/* NEU 1.8: Prozess einer laufenden App mit dieser Titel-Nummer (z. B. die Oberfläche der ELF, PSCL00002) - Rückgabe wie app_prozess */
int app_prozess_von(const char *id);
/* NEU 1.4-2.0: laufende Apps (Programm .../eboot.bin) als "Nummer Pfad; ..." fürs Kernel-Protokoll. Anzahl, -1 = nicht lesbar */
int app_eboot_pfade(char *aus, size_t n);
/* NEU 2.0 (Prüfung 773): 1 = die App in dieser ELF (gepackt) ist vollständig und unverändert. Nur Rechnen */
int app_teile_heil(void);
/* App anlegen bzw. erneuern (Dateien + Start-Recht + Markierung). 1 = ok, -1 = Fehler (Text in t). Nur die echte Fassung. */
int app_dateien_schreiben(char *t, size_t n);
/* eigene Dateien der App entfernen (nur bekannte Namen, Ordner nur wenn danach leer). 1 = entfernt, 0 = war nicht da, -1 = Rest (Text in t) */
int app_dateien_entfernen(char *t, size_t n);
/* NEU 1.4: Start-Recht (0777) an den App-Dateien setzen (FTP-Kopie), nur im eigenen Ordner. Anzahl geänderter Einträge */
int app_startrecht_setzen(void);
/* NEU 1.4: ShadowMount hat die App aufgegriffen (mount.lnk in /user/app/PSCL00001 zeigt auf unseren Ordner) - nur lesen */
int app_mount_lnk_da(void);
/* NEU 2.0 (B16): läuft ShadowMount(+)? 1 = ja, 0 = nein, -1 = Prozessliste nicht lesbar */
int app_sm_laeuft(void);
/* NEU 2.0 (B16): die App PSCL00001 öffnen wie ein Druck auf die Kachel. Rückgabe Sonys Code: >= 0 die appId (ok, Test .102: 0x2018), < 0 Fehler */
int app_oeffnen(void);
