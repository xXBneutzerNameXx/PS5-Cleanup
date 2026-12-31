/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_schutz.c - Schutzliste, 1:1 aus Kern.cs (1.0.5):
 *   AstroPfad, GESPERRT, ERLAUBT, Erlaubt, OhneVerknuepfung.
 * Die Muster sind WÖRTLICH aus Kern.cs übernommen (nur die C#-Verkettung
 * "..." + KONSTANTE + "..." ist hier als C-Textverkettung geschrieben).
 *
 * WICHTIG: Hier wird nichts neu interpretiert. Der Selbstschutz der
 * ELF-Version (Schritt 6) kommt als eigene, ZUSÄTZLICHE Sperre davor -
 * er kann nur mehr sperren, nie etwas erlauben.
 */
#include "kern.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

static void melde_nichts(void *c, const char *t) { (void)c; (void)t; }
static void warte_echt(void *c, int ms) { (void)c; usleep((useconds_t)ms * 1000); }   /* wie Thread.Sleep */

kern *kern_neu(zugriff *z)
{
    arena *a = arena_neu();
    kern *k = a_hole(a, sizeof *k);
    k->a = a;
    k->S = sitzung_neu(z, a);
    k->melde = melde_nichts; k->warte = warte_echt; k->nach_anhalten = NULL;
    k->ga = arena_neu();
    pthread_mutex_t *m = a_hole(a, sizeof *m); pthread_mutex_init(m, NULL); k->groessen_sperre = m;
    k->SM_GRUND = "";
    k->SONY_WARTEN_S = 300;   /* NEU 1.1: bis 1.0.10 fest 60 s */
    zugriff_besitzer_bekannt = kern_ordner_bekannt;   /* NEU 1.0.10: Besitzer-Wechsel nur im Ordner eines bekannten Programms (zugriff.h) */
    k->LINK_CACHE = mt_neu(false);                     /* StringComparer.Ordinal */
    /* Suche: Wörterbücher wie in Suche.cs (H.Tab = ohne Groß/klein) */
    k->LEER_DANACH = mt_neu(true); k->TITEL_CACHE = mt_neu(true); k->NAMEN_CACHE = mt_neu(true);
    k->NPWR_NAMEN = mt_neu(true); k->NPWR_GALERIE = mt_neu(true); k->GALERIE_NAMEN = mt_neu(true);
    k->VERKNUEPFT = mt_neu(true); k->VERK_ANDERS = mt_neu(true); k->VERK_SPST = mt_neu(true); k->VERK_BELEG = mt_neu(true); k->INSTALLIERT = mt_neu(true); k->SPIEL_DA = mt_neu(true);   /* NEU 1.0.7 */
    k->SID_KAPUTT = mt_neu(true); k->SID_GEZAEHLT = mt_neu(true); k->REST_NAMEN = mt_neu(true);
    k->QuelleInfo = mt_neu(true); k->ORDNER_CACHE = mt_neu(true);
    k->APP_ROH = "";
    k->PFAD_GROESSE = mt_neu(false);                   /* StringComparer.Ordinal */
    return k;
}
void kern_frei(kern *k) { if (k) { arena *ga = k->ga; arena *sa[4]; int sn = k->SUCH_N; for (int i = 0; i < sn && i < 4; i++) sa[i] = k->SUCH_A[i];
    kern_rezept_frei(k); kern_elf_merk_frei(k); arena_frei(k->a); arena_frei(ga); for (int i = 0; i < sn && i < 4; i++) arena_frei(sa[i]); } }   /* NEU 1.2: auch der Speicher der Suchen */   /* 1.0.10: Rezept dieser Suche vergessen */
void kern_melde(kern *k, const char *t) { k->melde(k->melde_ctx, t); }

/* -------------------------------------------------------------
 * Schutzliste
 * -------------------------------------------------------------
 * (bis 1.0.10 hier kern_astro_pfad - Astro's Playroom ist seit 1.0.6 ein normales Spiel, die Listen blieben leer; NEU 1.1 entfernt) */

static const char *const GESPERRT[] = {
    /* 1.0.6: die Astro-Sperren aus 1.0.5 sind weg (Astro ist ein normales Spiel) */
    "^/user/appmeta/external$", "^/user/appmeta/addcont$",
    "^/user/home/[^/]+/savedata[^/]*/(NPXS|sce_)",
    "^" M2 "/user(/|$)", "^" M2 "/system_data(/|$)", "^" M2 "/lost\\+found(/|$)",
    "^" USB_ERW "/user(/|$)", "^" USB_ERW "/system_data(/|$)", "^" USB_ERW "/lost\\+found(/|$)",   /* NEU 1.0.6: USB wie M.2 */
    "/app/NPXS", "/appmeta/NPXS", "/patch/NPXS", "/addcont/NPXS", "^/user/download/NPXS",
    "^/user/license/(act\\.dat|nobackup)", "^/user/system/share/(trophy|share_)",
    "^/user/catalog_downloader/[^/]+$" };
static const char *const ERLAUBT[] = {
    /* NEU 1.0.6 (Nutzer-Protokoll 28.10.2026, Sony-Ordner "push_resource"): unter appmeta und download nur Spielnummern */
    "^/user/(app|patch|addcont)/[A-Za-z]{4}\\d{5}(/|$)", "^/user/appmeta/(addcont/|external/addcont/)?[A-Za-z]{4}\\d{5}(/|$)",
    "^/user/home/[^/]+/savedata/[^/]+", "^/user/home/[^/]+/savedata_prospero/[^/]+",
    "^/user/home/[^/]+/trophy/[^/]+", "^/user/home/[^/]+/trophy2/[^/]+",
    "^/user/home/[^/]+/webkit/shell/local$",
    /* NEU 2.0 (Test .24 25.12.2026 "Alles bereinigen"): Statistik zur Trophäen-Liste, Notizen zum Cloud-Abgleich der Spielstände,
     * Kachelbilder eines Spiels - nur genau diese Dateien bzw. Ordner */
    "^/user/home/[^/]+/np_uds/nobackup/stats/NPWR\\d{5}_\\d{2}(/|$)",
    "^/user/home/[^/]+/savedata(_prospero)?_for_cloud/(sync|auto_sync)/[A-Z]{4}\\d{5}(_local)?\\.dat$",
    "^/user/appmeta/push_resource/[A-Za-z]{4}\\d{5}(/|$)",
    "^/user/av_contents/[^/]+/[^/]+",
    "^/user/data/[^/]+", "^/user/download/[A-Za-z]{4}\\d{5}(/|$)",
    "^/user/homebrew/var/cache(/|$)", "^/user/homebrew(/var)?$",   /* NEU 1.9: Zwischenspeicher von Homebrew-Programmen; die Ordner darüber nur leer */
    "^/user/_zu_loeschen_[^/]+", "^" M2 "/[^/]+",
    "^" USB_ERW "/[^/]+", "^/mnt/usb\\d+/[^/]+" };   /* NEU 1.0.6: USB-Speicher wie M.2, USB-Stick (nur einzeln angeboten) */
#define ANZ(x) ((int)(sizeof(x) / sizeof((x)[0])))

/* NEU 1.1 (U16): Zwischendatei der Teilen-/Aufnahmefunktion der PS5, z. B.
 * /user/av_contents/content_tmp/sharevideo_f6754cdb_hdr.webm - kommt und geht, kann gerade
 * beschrieben werden. Nie anbieten, nie löschen. Andere WebM-Dateien sind nicht betroffen. */
bool kern_laufende_aufnahme(const char *p)
{
    return p && h_m(p, "^/user/av_contents/content_tmp/sharevideo_[0-9A-Fa-f]+_(hdr|sdr)\\.webm$");   /* NEU 18.11.2026 (#22, FW 13.60): auch _sdr */
}

/* NEU 1.1 (S5): Was PS5 Cleanup NIE anfasst - hier ausdrücklich aufgeschrieben, zusätzlich zur Liste aus
 * 1.0.5 (die all das schon nicht erlaubt). Kann nur sperren, nie erlauben. Die Ausnahmen (?!...) sind genau
 * die Einzelfälle, die 1.0.5 erlaubt - am Ergebnis der Prüfliste ändert sich dadurch nichts.
 *  Systemsoftware/Systembereiche, Sony-Apps, Systemeinstellungen, Laufwerks-Kopplung, Konten,
 *  Aktivierung und echte Lizenzen, eingebundene Spiele (ShadowMount) und Wechselmedien. */
static const char *const NIE[] = {
    "^/(system|system_ex|preinst|preinst2|update|dev|proc|app0|hostapp|data|usr|lib|etc|bin|sbin|var|tmp)(/|$)",
    "^/mnt/(sandbox|pfs|shadowmnt|rnps|disc|host|nfs|ext\\d+/system_data|ext\\d+/lost\\+found)(/|$)",
    /* NEU 1.0.10 (da_Chris86 12.11.2026, Durchsicht seiner PS5): je App angelegte Ordner (Web-Zwischenspeicher, ps4mount) und die Sicherung
     * eines Tools neben Sonys App-Datenbank - nur genau diese Formen (kern_erlaubt), nie NPXS, nie Sonys eigene Dateien */
    "^/system_data(/|$)(?!priv/appmeta/(external/)?[A-Z]{4}\\d{5}$|priv/error/history/[^/]+\\.json$|httpcache/nobackup/[A-Z]{4}\\d{5}$|"
        "ps4mount$|ps4mount/(app|patch|stage|addcont)$|ps4mount/(app|patch|stage|addcont)/[A-Z]{4}\\d{5}$|priv/mms/(app|appinfo)\\.db\\.[A-Za-z0-9_-]+\\.bak$|"
        "krakenmount$|krakenmount/app$|krakenmount/app/[A-Z]{4}\\d{5}$)",   /* NEU 1.9: Kraken Mount wie ps4mount */
    "^/user/home/[^/]+/?$",
    "^/user/home/[^/]+/(?!savedata/[^/]|savedata_prospero/[^/]|trophy/[^/]|trophy2/[^/]|webkit/shell/local$|"
        "np_uds/nobackup/stats/NPWR\\d{5}_\\d{2}(/|$)|savedata(_prospero)?_for_cloud/(sync|auto_sync)/[A-Z]{4}\\d{5}(_local)?\\.dat$)",   /* NEU 2.0 (Test .24 25.12.2026): Trophäen-Statistik und Cloud-Notizen - nur genau diese Dateien (ERLAUBT) */
    "^/user/license(/|$)(?!fake[^/]+\\.(rif|idx)$)",
    "^/user/system(/|$)(?!share/[A-Z]{4}\\d{5}$)",
    "^/user/(priv|common|sshared|music_player_service|devlog|lost\\+found|playgo|savedata|catalog_downloader|np_uds|trophy|trophy2|bgft|temp|app|appmeta|patch|addcont|download|av_contents|data|home)/?$",
    "^/user/(app|appmeta|patch|addcont|download)/NPXS",
    /* NEU 1.1 (Anforderungen 27.10.2026, Codex-Prüfung 7): Sony-Apps auch in Unterordnern der Kachel-Infos */
    "^/user/appmeta/(.+/)?NPXS",
};
/* NEU 1.0.7 (Recherche 31.10.2026, doku/recherche_shadowmount_ffpkg + recherche_tools_B): Einhängeordner der Tools
 * (ps5upload, kstuff-lite, garlic) und die Merkdatei, mit der ShadowMount kstuff vom Einhängen abhält. Zusätzlich lehnt
 * die Löschschicht jeden eingehängten Ordner ab (zugriff_datei.c, einbindung()). (Bis 1.0.10 nicht im Vergleichsmodus 1.0.6 der Tests -
 * 1.0.5 bot .kstuff_noautomount noch an; NEU 1.1 gibt es den Vergleichsmodus nicht mehr.) */
static const char *const NIE_107[] = {
    "^/mnt/ps5upload(/|$)",
    "^/user/data/(imgmnt|save_mnt|mount_sd|mount_owner)(/|$)",
    /* NEU 2.0 (O3): .kstuff_noautomount nicht mehr hier - sie steht nur in der Löschliste der ShadowMount-Einstellungen (kern_suche.c) */
    "^/user/data/(homebrew/)?[^/]+/folder-source(/|$)",   /* LZ4 Game Compressor: eingeblendetes Spiel-Original (31.10.2026) */
    "^/user/data/PS5-Cleanup-(Protokolle|Logs)(/|$)",            /* NEU 02.11.2026: Protokolle von PS5 Cleanup ohne USB-Stick (Ordner, je Lauf eine Datei) */
    "^/mnt/ext1/PS5-Cleanup-(Protokolle|Logs)(/|$)",             /* NEU 02.11.2026 17:23: dasselbe auf der M.2 (interne Platte voll) */
};
/* NEU 1.0.7 (Recherche 31.10.2026): Bild/Beschreibung eines Spielstands - nur zusammen mit dem Spielstand (kern_suche.c), nie NPXS/sce_ */
static bool spielstand_meta(const char *p)
{
    return h_m(p, "^/user/home/[^/]+/savedata(_prospero)?_meta/(user/)?[A-Z]{4}\\d{5}$") && !h_m(p, "/NPXS");
}
/* NEU 1.0.7 (da_Chris86 31.10.2026 17:00, Ausnahme zu "/system_ex nie anfassen"; Recherche: ShadowMountPlus sm_filesystem.c legt
 * /system_ex/app/<Kennung> als Einhängeordner an und löscht ihn nie): leere Einhängeordner. Nie NPXS (Sony), nie PSCL (PS5 Cleanup),
 * nie FAKE00000 (Homebrew Launcher). FAKE78xxx (Spiele aus Playden) seit 1.0.10 wie jedes andere Spiel (da_Chris86 12.11.2026: sie stehen im
 * Block von Playden und lassen sich löschen; bis 1.0.9: "nur in Playden entfernen"). Playden selbst
 * (FAKE77031) seit 03.11.2026 (da_Chris86 15:11, PS5-Test: Playden ganz gelöscht, sein leerer Ordner blieb) wie jedes andere Spiel:
 * nur leer und nur, wenn Playden nicht mehr installiert ist. Angeboten nur leer, ohne installiertes Spiel; gelöscht nur mit rmdir
 * (NurLeer), eingehängte lehnt die Löschschicht ab. */
/* NEU 1.1 (da_Chris86 15.11.2026 09:01, Bestandsaufnahme seiner PS5: /system_ex/app/LNCH00005 und FAKE00000 blieben): auch die Startordner
 * fremder Apps (kern_art.c kern_app_startordner). Darum seit 1.1 auch FAKE00000 - das ist kein Sony-Ordner, sondern der Startordner,
 * den Homebrew-Programme (websrv/hbldr) anlegen und bei Bedarf selbst neu anlegen (bis 1.0.10: "nie FAKE00000 (Homebrew Launcher)"). */
/* NEU 1.9 (Testkonsole .102 19.12.2026, Abgleich mit der Bestandsaufnahme der leeren Konsole vom 12.12.): nexHEN legt für seine Toolbox
 * auf dem Startbildschirm sieben Symbole in den Systembereich (Terminal, Puzzleteil, Controller, Kiste, Zahnrad, nexHEN-Logo) und räumt sie
 * nie weg. Sony hat dort keine Dateien dieser Namen (Bestandsaufnahme 12.12.2026). Nur genau diese Dateien, nie Ordner, nie etwas anderes
 * unter /system_ex (da_Chris86 19.12.2026 09:23: "wir können auch diese Daten löschen"). */
bool kern_nexhen_symbol(const char *p)
{
    return p && (h_m(p, "^/system_ex/vsh_asset/(h[1-5]|nexHENic)\\.png$")
                 || !strcmp(p, "/system_ex/rnps/apps/NPXS40008/assets/src/modules/categoriesList/assets/texture/nexhen_sicon.png"));
}
static bool sm_leerer_ordner(const char *p)
{
    return h_m(p, "^/system_ex/app/[A-Z]{4}\\d{5}$") && !h_m(p, "/(NPXS|PSCL)\\d{5}$");
}
bool kern_nie_anfassen(const char *p)
{
    if (spielstand_meta(p)) return false;
    if (sm_leerer_ordner(p)) return false;
    if (kern_nexhen_symbol(p)) return false;   /* NEU 1.9 */
    for (size_t i = 0; i < sizeof NIE / sizeof NIE[0]; i++) if (h_m(p, NIE[i])) return true;
    for (size_t i = 0; i < sizeof NIE_107 / sizeof NIE_107[0]; i++) if (h_m(p, NIE_107[i])) return true;
    return false;
}

static bool erlaubt_innen(kern *k, arena *a, const char *p)
{
    if (p == NULL) return false;
    if (h_m(p, "(^|/)\\.\\.?(/|$)") || h_m(p, "//") || h_m(p, "\\s$") || h_steuerzeichen(p) || !h_m(p, "^/")) return false;
    if (h_m(p, "./$")) return false;                             /* NEU 1.1 (Codex-Prüfung 7): "/x/" umginge Sperren mit $ */
    if (kern_laufende_aufnahme(p)) return false;                 /* NEU 1.1 (U16) */
    /* NEU 03.11.2026 (da_Chris86 17:51: "intern ja, USB nein"): alte Protokolle auf der Konsole - nur in kern_alte_protokolle_weg */
    /* NEU 1.7 (Weg B): ein altes Protokoll steht in der Liste und ist wie jede Datei wählbar - nie das laufende, der Ordner nur hier */
    if (kern_altes_protokoll(k, p)) return true;
    if (k->PROTOKOLLE_FREI && h_m(p, "^(/user/data|/mnt/ext1)/PS5-Cleanup-(Protokolle|Logs)$")) return true;
    if (kern_nie_anfassen(p)) return false;                      /* NEU 1.1 (S5) */
    if (spielstand_meta(p)) return true;                         /* NEU 1.0.7: geht nur mit dem Spielstand (eigene Zeile gibt es nicht) */
    if (sm_leerer_ordner(p)) return true;                        /* NEU 1.0.7: leerer Einhängeordner (nur rmdir) */
    if (kern_nexhen_symbol(p)) return true;                      /* NEU 1.9: Symbole von nexHEN im Systembereich */
    /* NEU 1.0.7: leere Arbeitsordner, die die PS5 für unsere eigene App anlegt - nur während der Selbstentfernung */
    if (k->SCHUTZ.frei && h_m(p, "^/user/(temp/share/PSCL00002|av_contents/content_tmp/PSCL0000[12])$")) return true;   /* 1.0.9: auch PSCL00001 */
    /* NEU 1.0.10 (PS5-Test 13.11.2026 22:18, Codex-Prüfung 213): der Zwischenordner, den die PS5 je App unter /user/temp/share anlegt - nur genau
     * dieser Ordner einer App-Kennung (gelöscht wird er nur leer, nur mit RMD); nie der eigene (oben), nie der eines Systemprogramms */
    if (h_m(p, "^/user/temp/share/[A-Z]{4}\\d{5}$") && !h_m(p, "/(PSCL0000[12]|NPXS\\d{5})$")) return true;
    /* NEU 1.0.9 (da_Chris86 08.11.2026, Bild aus 1.0.8): sonst nie - die allgemeine Regel für /user/av_contents erlaubte den eigenen
     * Aufnahme-Zwischenordner bisher immer, so stand er in der Liste der Reste (die PS5 legt ihn beim Start von PS5 Cleanup neu an) */
    if (h_m(p, "^/user/av_contents/content_tmp/PSCL0000[12]$")) return false;
    /* NEU 1.0.7: Installationsdaten (PlayGo) eines Spiels - einzelne Content-ID-Ordner, nie der Ordner selbst, nie NPXS */
    if (h_m(p, "^/user/playgo/(app|patch|addcont)/[A-Z]{2}\\d{4}-[A-Z]{4}\\d{5}_\\d{2}-[A-Z0-9]{16}$")) return !h_m(p, "-NPXS");
    /* M.2- und USB-Verwaltung (USB NEU 1.0.6): nur einzelne Spiele/Updates, nie die Ordner selbst */
    if (h_m(p, "^(" M2 "|" USB_ERW ")/user/(app|patch)/[^/]+$")) return !h_m(p, "/NPXS");
    if (h_m(p, "^(" M2 "|" USB_ERW ")/user/addcont/[A-Z]{4}\\d{5}(/[^/]+)?$")) return !h_m(p, "/NPXS");
    /* Kachel-Infos der PS5: nur einzelne Spiel-/App-Kennungen, nie NPXS, external */
    if (h_m(p, "^" SYS_META "/[A-Z]{4}\\d{5}$")) return !h_m(p, "/NPXS");
    /* Merkzettel für Spiele auf externen USB-Platten */
    if (h_m(p, "^" SYS_META "/external/[A-Z]{4}\\d{5}$")) return !h_m(p, "/NPXS");
    /* NEU 1.9 (Prüfung 719 P2-1): die Kachelbilder dazu (icon0, pic0 ...) - die Suche bietet sie seit 21.12.2026 an, gelöscht werden durften
     * sie nicht (SICHERHEITSSTOPP, FEHLER); nur einzelne Spiel-/App-Kennungen, nie NPXS, nie der Ordner external selbst */
    if (h_m(p, "^/user/appmeta/external/[A-Z]{4}\\d{5}(/|$)")) return !h_m(p, "/NPXS");
    /* Fake-Lizenzen des Jailbreaks (act.dat und nobackup/ = echte Lizenzen, nie) */
    if (h_m(p, "^/user/license/fake[^/]+\\.(rif|idx)$")) return true;
    /* Share-Einstellungen einzelner Spiele (trophy/ und die .mst-Datei nie) */
    if (h_m(p, "^/user/system/share/[A-Z]{4}\\d{5}$")) return !h_m(p, "/NPXS");
    /* Store-Bildercache */
    if (h_m(p, "^/user/catalog_downloader/(conceptmeta|appmeta)/[^/]+$")) return true;
    /* temporäre Dateien: nur Inhalte, nie die Ordner selbst */
    if (h_m(p, "^/user/(bgft/trash|savedata/temp|temp/gls/screenshot|temp/video_recording|temp/common_temp/telemetry)/[^/]+$")) return true;
    /* Fehlerberichte: nur die einzelnen .json-Dateien */
    if (h_m(p, "^/system_data/priv/error/history/[^/]+\\.json$")) return true;
    /* NEU 1.0.10: Web-Zwischenspeicher und ps4mount-Daten einer App (je Kennung, nie NPXS), Sicherung eines Tools neben Sonys App-Datenbank
     * (app.db.<Name>.bak - nie Sonys eigene Dateien, nie ein namenloses app.db.bak) */
    if (h_m(p, "^/system_data/(httpcache/nobackup|ps4mount/(app|patch|stage|addcont)|krakenmount/app)/[A-Z]{4}\\d{5}$")) return !h_m(p, "/NPXS");   /* 1.9: krakenmount/app */   /* 1.3: addcont (ps4mount HOLD_DIR "/addcont/<Kennung>") */
    /* NEU 1.0.10 (13.11.2026): das Gerüst von ps4mount selbst - die Suche bietet es nur an, wenn ps4mount weg ist und alles leer ist (nur RMD) */
    if (h_m(p, "^/system_data/ps4mount(/(app|patch|stage|addcont))?$")) return true;
    if (h_m(p, "^/system_data/krakenmount(/app)?$")) return true;   /* NEU 1.9: leeres Gerüst von Kraken Mount (nur RMD, nach seinen Daten) */
    if (h_m(p, "^/system_data/priv/mms/(app|appinfo)\\.db\\.[A-Za-z0-9_-]+\\.bak$")) return !h_m(p, "\\.db\\.bak\\.bak$");
    /* Trophäen-Pakete der Spiele */
    htreffer tm = h_mt(a, p, "^/user/(trophy/conf|trophy2/nobackup/conf|np_uds/nobackup/conf)/(NPWR\\d{5}_\\d{2})$");
    if (tm.ok) return true;
    /* niemals: Systemordner, Konto, Lizenzen, Sony-Systemanwendungen */
    for (int i = 0; i < ANZ(GESPERRT); i++) if (h_m(p, GESPERRT[i])) return false;
    for (int i = 0; i < ANZ(ERLAUBT); i++) if (h_m(p, ERLAUBT[i])) return true;
    return false;
}

/* NEU 1.0.8 (Codex-Prüfung 74): Ordner der Test-Fassung (Mitschnitt, Bilder) - weder er noch etwas darin noch ein Ordner darüber wird
 * angeboten oder gelöscht, auch nicht von der Selbstentfernung (alle Löschwege fragen kern_erlaubt). Die Oberfläche füllt die Liste in
 * jeder Fassung (Codex-Prüfung 75). Groß/klein egal (Codex-Prüfung 75): auf dem USB-Laufwerk (exFAT) ist "ps5-cleanup-test" derselbe Ordner. */
static bool gleich_ci_n(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        unsigned char x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (x >= 'A' && x <= 'Z') x = (unsigned char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (unsigned char)(y + 32);
        if (x != y) return false;
        if (x == 0) return true;
    }
    return true;
}
bool kern_test_ordner(const kern *k, const char *p)
{
    if (!p || k->TEST_ORDNER.n == 0) return false;
    size_t l = strlen(p);
    if (l == 1 && p[0] == '/') return true;
    for (int i = 0; i < k->TEST_ORDNER.n; i++) {
        const char *t = k->TEST_ORDNER.e[i]; size_t tl = strlen(t);
        if (l >= tl && gleich_ci_n(p, t, tl) && (p[tl] == 0 || p[tl] == '/')) return true;   /* der Ordner selbst oder etwas darin */
        if (l < tl && gleich_ci_n(t, p, l) && t[l] == '/') return true;                       /* ein Ordner darüber */
    }
    return false;
}
bool kern_erlaubt(kern *k, const char *p)
{
    if (kern_test_ordner(k, p)) return false;
    arena *a = arena_neu();
    bool r = erlaubt_innen(k, a, p);
    arena_frei(a);
    return r;
}

/* Steckt in einem Ordner auf dem Weg eine Verknüpfung (Symlink)? Dann
 * könnte der Pfad ganz woanders hinzeigen (z.B. auf die M.2) - solche Pfade
 * werden nie gelöscht. (Der letzte Teil selbst darf eine Verknüpfung sein -
 * DELE entfernt dann nur die Verknüpfung.) */
static int teile_pfad(arena *a, const char *p, const char ***aus)   /* p.Split('/') */
{
    int n = 1; for (const char *c = p; *c; c++) if (*c == '/') n++;
    const char **t = a_hole(a, sizeof(char *) * (size_t)n);
    int i = 0; const char *anf = p;
    for (const char *c = p;; c++) {
        if (*c == '/' || *c == 0) { t[i++] = a_kopie_n(a, anf, (size_t)(c - anf)); anf = c + 1; if (!*c) break; }
    }
    *aus = t;
    return n;
}

bool kern_ohne_verknuepfung(kern *k, const char *p)
{
    arena *a = k->a;
    const char **teile; int n = teile_pfad(a, p, &teile);
    const char *weg = "";
    for (int i = 1; i < n - 1; i++) {
        const char *eltern = weg[0] == 0 ? "/" : weg;
        weg = VERB(a, weg, "/", teile[i]);
        if (!mt_hat(&k->LINK_CACHE, eltern)) mt_setze(a, &k->LINK_CACHE, eltern, s_liste(k->S, eltern, true));
        dliste *l = mt_hole(&k->LINK_CACHE, eltern);
        if (l == NULL) return true;                    /* gibt es nicht -> nichts zu löschen */
        datei *e = NULL;
        for (int j = 0; j < l->n; j++) if (strcmp(l->e[j].name, teile[i]) == 0) { e = &l->e[j]; break; }
        /* nicht gefunden, obwohl der Ordner darüber da ist: nur weitermachen,
         * wenn es den ganzen Pfad wirklich nicht gibt */
        if (e == NULL) return !s_existiert(k->S, p);
        if (e->ist_link || !e->ist_ordner) return false;
    }
    return true;
}
