/* PS5 Cleanup - Sicherheitsprüfung (unabhängiger Prüfbericht 25.10.2026): Tests S2, S3, S5, U17
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *   test_sicherheit s2|s3|s5|u17 <hier> [schutz]      Testbaum in <hier>/w (Kopie; bei s2/u17 wird gelöscht)
 */
#include "../../kern/kern.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static void melde_log(void *c, const char *t) { (void)c; (void)t; }
static bool nein(void *c) { (void)c; return false; }
static int hook_ende(void) { return NACH_ANHALTEN_ENDE; }   /* NEU 2.1 (F-126) */
static int hook_n; static int hook_test(void) { hook_n++; return 2; }   /* NEU 1.0.10 (14.11.2026): Programme schließen (nur PS5-App) */
static bool da(const char *p) { struct stat st; return lstat(p, &st) == 0; }
/* NEU 2.0 (#3200): Reihenfolge - gewähltes laufendes Spiel schließen, erst dann ShadowMount anhalten, danach die übrigen Programme */
static bool gemeldet(const char *was);
static int vor_n, vor_zu_spaet; static void hook_vor(void) { vor_n++; if (hook_n || gemeldet("Halte ShadowMount an")) vor_zu_spaet++; }
static int prog_aus(const char *n) { (void)n; return 0; }
static int prog_an(const char *n) { (void)n; return 1; }
static kern *K; static arena *A0; static const char *W;
/* NEU 1.4 (Rückmeldung #276): Einhängeliste im Test - orion2 eingebunden, orion3 nicht feststellbar, sonst nichts */
static int t_quelle_npxs(arena *a, const char *p, const char **wo) { (void)a; if (wo) *wo = NULL; if (!strncmp(p, "/user/data/orion2", 17)) return 1; if (!strncmp(p, "/user/data/orion3", 17)) return -1; return 0; }

static volatile int such_fehler;
static const char *such_text = "";
static void neu(bool schutz)
{
    datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = melde_log;
    such_fehler = 0; such_text = "";
    VERSUCHE {
        if (schutz) { kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); }
        kern_suche_funde(K);
    } FANGE { such_fehler = 1; such_text = a_kopie(A0, ausn_text); } ENDE_VERSUCHE;
}
/* steckt p (oder etwas darunter / darüber) in irgendeinem angebotenen Eintrag? */
static bool angeboten(const char *p)
{
    size_t l = strlen(p);
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
        for (int j = 0; j < f->Pfade.n; j++) { const char *q = f->Pfade.e[j]; size_t m = strlen(q);
            if (!strcmp(q, p) || (m < l && !strncmp(p, q, m) && p[m] == '/') || (l < m && !strncmp(q, p, l) && q[l] == '/')) return true; } }
    return false;
}
/* NEU 27.10.2026: steckt p in einem WÄHLBAREN (nicht gesperrten) Eintrag? Geschütztes steht seitdem sichtbar gesperrt da. */
/* 1.0.6 Fix: steht genau dieser Pfad (als Ganzes) in einem Eintrag? */
static bool genau_angeboten(const char *p)
{
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], p)) return true; }
    return false;
}
static bool angeboten_frei(const char *p)
{
    size_t l = strlen(p);
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Gesperrt) continue;
        for (int j = 0; j < f->Pfade.n; j++) { const char *q = f->Pfade.e[j]; size_t m = strlen(q);
            if (!strcmp(q, p) || (m < l && !strncmp(p, q, m) && p[m] == '/') || (l < m && !strncmp(q, p, l) && q[l] == '/')) return true; } }
    return false;
}
/* NEU 1.0.8 (Arbeitsplan 3.5): Meldungen sammeln; "warten" legt einen gelöschten Tool-Ordner wieder an (wie ein laufendes Tool) */
static sliste MELD; static const char *WIEDER = NULL;
static void melde_sammeln(void *c, const char *t) { (void)c; sl_add(A0, &MELD, a_kopie(A0, t ? t : "")); }
static void warte_und_anlegen(void *c, int ms) { (void)c; (void)ms; if (WIEDER) mkdir(WIEDER, 0755); }
static bool gemeldet(const char *was) { for (int i = 0; i < MELD.n; i++) if (strstr(MELD.e[i], was)) return true; return false; }
static bool geschuetzt(const char *p) { for (int i = 0; i < K->SCHUTZ.pfade.n; i++) if (!strcmp(K->SCHUTZ.pfade.e[i], p)) return true; return false; }
static const char *w(const char *p) { return VERB(A0, W, p); }
static void komplett(void)
{
    kern_waehle_komplett(K, true, true);
    ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
    printf("ERG Fehler=%d Abgebrochen=%s\n", e.Fehler, e.Abgebrochen ? "True" : "False");
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 3) { fprintf(stderr, "Aufruf: test_sicherheit s2|s3|s5|u17 <hier> [schutz]\n"); return 2; }
    const char *art = argv[1]; bool schutz = argc >= 4 && !strcmp(argv[3], "schutz");
    A0 = arena_neu(); W = VERB(A0, argv[2], "/w");
    printf("== %s %s\n", art, schutz ? "mit Selbstschutz" : "ohne Selbstschutz");
    if (!strcmp(art, "s2")) {                 /* PS5 Cleanup unter anderem Namen / an anderem Ort */
        neu(true);
        pruefe(!such_fehler, "Suche läuft");
        /* NEU 1.4 (#312, da_Chris86 28.11.2026): Kopien von PS5 Cleanup werden nicht mehr gesucht und nicht geschützt - die .elf läuft im
         * Arbeitsspeicher; eine Kopie ist eine Datei wie jede andere */
        pruefe(!geschuetzt("/user/data/pldmgr/local/ps5c/ps5c.elf"), "seit #312: umbenannte Kopie im Payload-Manager-Ordner nicht geschützt");
        pruefe(!geschuetzt("/mnt/ext1/meinordner/ohne_endung"), "seit #312: Kopie ohne Dateiendung auf der M.2 nicht geschützt");
        pruefe(!geschuetzt("/user/data/payloads/fremd.elf"), "fremde ELF ohne Kennung nicht geschützt");
        pruefe(!geschuetzt("/user/data/notiz.txt"), "Textdatei, die die Kennung nur erwähnt, nicht geschützt");
        pruefe(K->SCHUTZ.kopien == 0 && K->SCHUTZ.pfade.n >= 1, a_fmt(A0, "seit #312: keine Suche nach Kopien (%d), nur die eigenen festen Orte geschützt (%d)", K->SCHUTZ.kopien, K->SCHUTZ.pfade.n));
        pruefe(angeboten_frei("/user/data/pldmgr/local/ps5c/ps5c.elf") && angeboten_frei("/mnt/ext1/meinordner/ohne_endung"), "seit #312: die Kopien stehen in wählbaren Einträgen");
        pruefe(angeboten("/user/data/payloads/fremd.elf"), "Ordner mit fremder ELF wird wie bisher angeboten");
        komplett();
        pruefe(!da(w("/user/data/pldmgr/local/ps5c/ps5c.elf")) && !da(w("/mnt/ext1/meinordner/ohne_endung")), "seit #312: vollständige Bereinigung inkl. M.2 löscht die Kopien mit");
        pruefe(da(w("/user/data/PS5Cleanup")), "die eigenen Daten /user/data/PS5Cleanup bleiben bis zum Schluss");
        pruefe(!da(w("/user/data/payloads/fremd.elf")), "fremde ELF wurde wie bisher gelöscht");
    }
    else if (!strcmp(art, "s3")) {           /* Lesefehler: nie raten */
        neu(schutz);
        if (getenv("FAILLIST")) {
            printf("SUCHE %s\n", such_fehler ? such_text : "lief durch");
            pruefe(such_fehler && !K->FUNDE_GUELTIG, "Ordnerliste nicht lesbar: Suche bricht ab, keine Liste");
            /* 1.0.6: der Homebrew Launcher wird nicht mehr gesucht - den Lesefehler meldet jetzt die Suche selbst (Abbruch bleibt) */
            if (schutz) pruefe(such_text && (strstr(such_text, "Sicherheitsprüfung nicht möglich") || strstr(such_text, "nicht vollständig gelesen")), a_fmt(A0, "Grund wird genannt: %s", such_text ? such_text : "-"));
        } else {
            pruefe(!such_fehler, "Suche läuft");
            bool drin = false;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) if (strstr(f->Pfade.e[j], "content_tmp/GESPERRT00")) drin = true; }
            if (schutz) pruefe(!drin, "nicht lesbarer Aufnahme-Zwischenordner wird nicht als leer angeboten");
            else printf("INFO ohne Selbstschutz (wie 1.0.5) angeboten: %s\n", drin ? "ja" : "nein");
        }
    }
    else if (!strcmp(art, "s5")) {           /* Systembereiche: nie */
        kern *k0 = kern_neu(NULL);
        const char *nie[] = {
            "/system/vsh/app/NPXS20001/eboot.bin", "/system_ex/app/NPXS40087", "/system_ex/app/NPXS40106/eboot.bin", "/preinst/x", "/update/PS5UPDATE.PUP", "/dev/ddd",
            "/system_data/settings", "/system_data/settings/system.dat", "/system_data/priv/mms/app.db", "/system_data/priv/license", "/system_data/priv/drm",
            "/system_data/priv/home/1a2b3c4d", "/system_data/priv/appmeta", "/system_data/priv/appmeta/NPXS40028", "/system_data/priv/updater", "/system_data/game",
            "/user/home", "/user/home/1a2b3c4d", "/user/home/1a2b3c4d/", "/user/home/1a2b3c4d/userinfo.dat", "/user/home/1a2b3c4d/savedata", "/user/home/1a2b3c4d/webkit",
            "/user/license", "/user/license/act.dat", "/user/license/nobackup", "/user/license/nobackup/x.rif", "/user/license/EP9000-PPSA01325_00-XXX.rif", "/user/license/ep9000.rif",
            "/user/system", "/user/system/share", "/user/system/share/trophy", "/user/system/share/share_settings.mst", "/user/system/notification", "/user/system/webkit",
            "/user/app", "/user/app/NPXS40140", "/user/appmeta/NPXS40028", "/user/patch/NPXS40001", "/user/addcont/NPXS40001", "/user/download/NPXS40001",
            "/user/priv", "/user/common", "/user/sshared", "/user/devlog", "/user/lost+found", "/user/playgo", "/user/savedata", "/user/trophy", "/user/trophy2", "/user/bgft", "/user/temp",
            "/user/data", "/user/av_contents", "/user/catalog_downloader",
            "/mnt/ext1", "/mnt/ext1/user", "/mnt/ext1/user/app", "/mnt/ext1/system_data", "/mnt/ext1/lost+found", "/mnt/ext0/system_data/x",
            "/mnt/usb0", "/mnt/shadowmnt/PPSA12345", "/mnt/shadowmnt/PPSA12345/eboot.bin", "/mnt/sandbox/x", "/mnt/pfs/x", "/mnt/disc/x",
            "/user/home/1a2b3c4d/savedata_prospero/sce_sdmemory", "/mnt/ext0", "/mnt/ext0/user", "/mnt/ext0/user/app", "/mnt/ext0/lost+found",
            "/data/homebrew", "/", "",
            /* NEU 27.10.2026 (Codex-Prüfung 7): Sony-Apps in Unterordnern der Kachel-Infos, Schrägstrich am Ende */
            "/user/appmeta/external/NPXS40140", "/user/appmeta/addcont/NPXS40140", "/user/appmeta/external/addcont/NPXS40140",
            "/user/appmeta/external/", "/user/appmeta/addcont/", "/user/data/etaHEN/", "/mnt/ext1/homebrew/",
            /* NEU 02.11.2026 (Prüfung p8, Befund 8): der Protokoll-Ordner ohne Stick wird nie angeboten - 1.7 (Weg B): die alten Protokolle darin
             * schon (unten bei "ja"), aber nie eine andere Datei und nie ein Name, der nicht genau das eigene Muster hat */
            "/user/data/PS5-Cleanup-Protokolle", "/user/data/PS5-Cleanup-Protokolle/", "/user/data/PS5-Cleanup-Protokolle/andere.txt",
            "/data/PS5-Cleanup-Protokolle", "/mnt/ext1/PS5-Cleanup-Protokolle", "/mnt/ext1/PS5-Cleanup-Protokolle/ps5cleanup_protokoll_1.txt",
            /* 1.4 (25.11.2026): neuer Name PS5-Cleanup-Logs / ps5cleanup_log_ - genauso gesperrt */
            "/user/data/PS5-Cleanup-Logs", "/user/data/PS5-Cleanup-Logs/ps5cleanup_log_2026-11-25_191554.txt/x", "/mnt/ext1/PS5-Cleanup-Logs",
            "/user/data/PS5-Cleanup-Logs/PS5CLEANUP_LOG_2026-11-25_191554.txt", "/user/data/PS5-Cleanup-Logs/sub/ps5cleanup_log_2026-11-25_191554.txt",
            /* NEU 2.0 (Abgleich 1.9 T2, O2 Befunde .24 25.12.2026): knapp neben den neu erlaubten Formen bleibt alles gesperrt */
            "/user/home/1a2b3c4d/np_uds", "/user/home/1a2b3c4d/np_uds/nobackup", "/user/home/1a2b3c4d/np_uds/nobackup/stats", "/user/home/1a2b3c4d/np_uds/nobackup/stats/x.dat",
            "/user/home/1a2b3c4d/np_uds/nobackup/stats/NPWR1234_00", "/user/home/1a2b3c4d/np_uds/nobackup/stats/NPWR12345_0", "/user/home/1a2b3c4d/np_uds/nobackup/stats/NPWR12345_00x",
            "/user/home/1a2b3c4d/np_uds/nobackup/conf/NPWR12345_00", "/user/home/1a2b3c4d/np_uds/stats/NPWR12345_00",
            "/user/home/1a2b3c4d/savedata_prospero_for_cloud", "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync", "/user/home/1a2b3c4d/savedata_for_cloud/auto_sync",
            "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync/PPSA12345", "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync/PPSA12345.dat.bak",
            "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync/PPSA12345.dat/x", "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync/PPSA1234.dat",
            "/user/home/1a2b3c4d/savedata_prospero_for_cloud/andere/PPSA12345.dat", "/user/home/1a2b3c4d/savedataX_for_cloud/sync/PPSA12345.dat",
            "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync/NPXS40001_local_x.dat",
            "/user/appmeta/push_resource/", "/user/appmeta/push_resource/NPXS40028", "/user/appmeta/push_resource/NPXS40028/icon0.png",
            "/user/appmeta/push_resource/PPSA1234", "/user/appmeta/push_resource/PPSA123456", "/user/appmeta/push_resource/icon0.png", NULL };
        int n = 0, frei = 0;
        for (int i = 0; nie[i]; i++) { n++; if (kern_erlaubt(k0, nie[i])) { frei++; printf("FAIL erlaubt: %s\n", nie[i]); } }
        pruefe(frei == 0, a_fmt(A0, "%d geschützte Pfade (System, Sony-Apps, Einstellungen, Konten, Aktivierung, echte Lizenzen, Wechselmedien): alle gesperrt", n));
        const char *ja[] = { "/user/appmeta/external/PPSA12345", "/user/appmeta/external/PPSA12345/icon0.png",   /* NEU 1.9 (Prüfung 719 P2-1) */
            "/user/app/PPSA12345", "/user/home/1a2b3c4d/savedata_prospero/PPSA12345", "/user/license/fakeEP0000-PPSA12345.rif",
            "/user/system/share/PPSA12345", "/system_data/priv/appmeta/PPSA12345", "/system_data/priv/error/history/1.json", "/user/data/etaHEN", "/mnt/ext1/homebrew",
            /* 1.0.6 (da_Chris86 28.10.2026): Astro wie jedes Spiel, USB wie M.2, USB-Stick (nur einzeln angeboten) */
            "/user/app/PPSA01325", "/user/home/1a2b3c4d/savedata_prospero/PPSA01325", "/mnt/ext0/user/app/PPSA12345", "/mnt/ext0/homebrew/x.exfat", "/mnt/usb0/websrv-ps5.elf",
            "/user/data/PS5-Cleanup-Protokolle2", "/mnt/ext1/PS5-Cleanup-Protokolle2", "/user/data/PS5-Cleanup-Logs2",
            /* 1.7 (Weg B): alte Protokolle stehen in der Liste und sind wählbar */
            "/user/data/PS5-Cleanup-Protokolle/ps5cleanup_protokoll_2026-11-02_165700.txt", "/mnt/ext1/PS5-Cleanup-Protokolle/ps5cleanup_protokoll_2026-11-02_172300.txt",
            "/user/data/PS5-Cleanup-Logs/ps5cleanup_log_2026-11-25_191554.txt",
            /* NEU 2.0 (Abgleich 1.9 T2, O2 Befunde .24 25.12.2026, kern_schutz.c ERLAUBT/NIE): Trophäen-Statistik, Cloud-Notizen, Kachelbilder */
            "/user/home/1a2b3c4d/np_uds/nobackup/stats/NPWR12345_00", "/user/home/1a2b3c4d/np_uds/nobackup/stats/NPWR12345_00/x.dat",
            "/user/home/1a2b3c4d/savedata_prospero_for_cloud/sync/PPSA12345.dat", "/user/home/1a2b3c4d/savedata_prospero_for_cloud/auto_sync/PPSA12345_local.dat",
            "/user/home/1a2b3c4d/savedata_for_cloud/sync/CUSA12345.dat", "/user/home/1a2b3c4d/savedata_for_cloud/auto_sync/CUSA12345_local.dat",
            "/user/appmeta/push_resource/PPSA12345", "/user/appmeta/push_resource/PPSA12345/icon0.png", NULL };   /* 02.11.2026: nur genau die Protokoll-Ordner sind gesperrt */
        int m = 0, gesperrt = 0;
        for (int i = 0; ja[i]; i++) { m++; if (!kern_erlaubt(k0, ja[i])) { gesperrt++; printf("FAIL gesperrt: %s\n", ja[i]); } }
        pruefe(gesperrt == 0, a_fmt(A0, "%d Pfade sind erlaubt (1.0.5 + 1.0.6: Astro, USB, USB-Stick)", m));
    }
    else if (!strcmp(art, "baum")) {         /* NEU 27.10.2026: Geschütztes UNTER einem erlaubten Ordner - Ordner bleibt ganz */
        neu(true);
        pruefe(!such_fehler, "Suche läuft");
        eintrag *gs = NULL, *fr = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false;
            for (int j = 0; j < f->Pfade.n; j++) { if (!strcmp(f->Pfade.e[j], "/mnt/ext1/test/sicherung")) gs = f; if (!strcmp(f->Pfade.e[j], "/mnt/ext1/test/frei")) fr = f; } }
        pruefe(gs && fr && !gs->Gesperrt, "Testordner auf der M.2 angeboten");
        if (gs && fr) {
            gs->Wahl = true; fr->Wahl = true;
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
            printf("ERG Fehler=%d\n", e.Fehler);
            pruefe(e.Fehler >= 1, "Sicherheitsstopp gemeldet");
            struct stat st; bool rechte = lstat(w("/mnt/ext1/test/sicherung/NPXS40140/param.json"), &st) == 0 && (st.st_mode & 0777) == 0644
                && lstat(w("/mnt/ext1/test/sicherung"), &st) == 0 && (st.st_mode & 0777) == 0750;
            pruefe(da(w("/mnt/ext1/test/sicherung/NPXS40140/param.json")) && da(w("/mnt/ext1/test/sicherung/eigenes.txt")), "Ordner mit Sony-App-Daten darin: komplett stehen geblieben");
            pruefe(rechte, "auch keine Rechte geändert (kein CHMOD)");
            pruefe(!da(w("/mnt/ext1/test/frei")), "anderer Ordner normal gelöscht");
        }
    }
    else if (!strcmp(art, "npxsdata")) {     /* NEU 1.4 (Rückmeldung #276): NPXS-Kopie im Ordner eines Programms unter /data */
        /* Codex-Prüfung 561 (1): der Vergleich je Eintrag der Einhängeliste (auf der PS5 über getmntinfo) */
        pruefe(zugriff_einbindung_trifft("/user/data/orion/system-apps", "/mnt/x", "/user/data/orion/system-apps/NPXS40001") == 1, "Einbindung: Elternordner als Quelle eingebunden -> betroffen");
        pruefe(zugriff_einbindung_trifft("/data/orion/system-apps/NPXS40001", "/system_ex/app/NPXS40001", "/user/data/orion") == 1, "Einbindung: Quelle als /data/... -> betroffen");
        pruefe(zugriff_einbindung_trifft("/dev/x", "/user/data/orion/mnt", "/user/data/orion/") == 1, "Einbindung: Einhängepunkt darin -> betroffen");
        pruefe(zugriff_einbindung_trifft("/user/data/orion2", "/mnt/y", "/user/data/orion") == 0, "Einbindung: orion2 ist nicht orion");
        pruefe(zugriff_einbindung_trifft("/user/data", "/mnt/sandbox/APPX00000_000/data", "/user/data/orion") == 0 && zugriff_einbindung_trifft("/data", "/mnt/sandbox/APPX00000_000/data", "/user/data/orion") == 0, "Einbindung: /data als Ganzes (Sandbox) zählt nicht");
        pruefe(zugriff_einbindung_trifft("/mnt/ext1/homebrew/Spiel A", "/system_ex/app/PPSA11111", "/mnt/ext1/homebrew/Spiel A/daten.pkg") == 1, "Einbindung: Datei in einem eingebundenen Spielordner auf der M.2 -> betroffen");
        pruefe(zugriff_einbindung_trifft("/mnt/usb0", "/mnt/sandbox/APPX00000_000/usb", "/mnt/usb0/log.txt") == 0 && zugriff_einbindung_trifft("/mnt/ext1/homebrew", "/mnt/x", "/mnt/ext1/homebrew/datei.pkg") == 0 && zugriff_einbindung_trifft("/mnt/ext1/homebrew/Spiel A", "/mnt/x", "/mnt/ext1/homebrew/Spiel AB/x") == 0,
               "Einbindung: ganzes Laufwerk, homebrew-Ordner oder ein anderes Spiel -> nicht betroffen");
        pruefe(zugriff_einbindung_trifft("/dev/lvd0", "/mnt/shadowmnt/PPSA00001", "/user/data/orion") == 0, "Einbindung: fremde Einbindung -> nicht betroffen");
        zugriff_quelle_eingebunden = t_quelle_npxs;
        neu(true);
        K->melde = melde_sammeln;   /* NEU 1.4: Hinweise prüfen */
        pruefe(!such_fehler, "Suche läuft");
        eintrag *o1 = NULL, *o2 = NULL, *o3 = NULL, *m2 = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false;
            for (int j = 0; j < f->Pfade.n; j++) { const char *p = f->Pfade.e[j];
                if (!strcmp(p, "/user/data/orion")) o1 = f; if (!strcmp(p, "/user/data/orion2")) o2 = f; if (!strcmp(p, "/user/data/orion3")) o3 = f; if (!strcmp(p, "/mnt/ext1/test/sicherung")) m2 = f; } }
        pruefe(o1 && o2 && o3 && !o1->Gesperrt && !o2->Gesperrt && !o3->Gesperrt, "Programm-Ordner unter /data mit NPXS-Kopie angeboten");
        if (o1 && o2 && o3) {
            o1->Wahl = true; o2->Wahl = true; o3->Wahl = true;
            /* die Art zählt nur für Anzeige und Hinweise (kern.h) - orion2/orion3 als Programm-Ordner, damit der Tool-Hinweis geprüft wird */
            o2->Art = ART_TOOL_DATEN; o3->Art = ART_TOOL_DATEN;
            if (m2) m2->Wahl = true;   /* 1.7 (da_Chris86 08.12.2026): NPXS verlässt die interne SSD nie - auf der M.2 ist es eine Kopie wie unter /data (bis 1.6: geschützt, Codex 561) */
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
            printf("ERG Fehler=%d\n", e.Fehler);
            pruefe(!da(w("/user/data/orion")), "NPXS-Kopie unter /data, nicht eingebunden: Ordner ganz gelöscht (#276)");
            pruefe(da(w("/user/data/orion2/system-apps/NPXS40001/param.json")) && da(w("/user/data/orion2/eigenes.txt")), "NPXS-Kopie unter /data, eingebunden: Ordner bleibt ganz");
            pruefe(da(w("/user/data/orion3/system-apps/NPXS40002/param.json")) && da(w("/user/data/orion3/eigenes.txt")), "NPXS-Kopie unter /data, Einbindung nicht feststellbar: Ordner bleibt ganz");
            pruefe(e.Fehler >= 2, "Sicherheitsstopp für die beiden übrigen gemeldet");
            /* NEU 1.4 (#276): Programm-Ordner (Programmdatei darin) mit Sicherheitsstopp - kein falscher Hinweis "Läuft dieses Tool gerade?" */
            pruefe(gemeldet("SICHERHEITSSTOPP") || gemeldet("SAFETY STOP"), "Sicherheitsstopp steht im Protokoll");
            pruefe(!gemeldet("Läuft dieses Tool gerade?") && !gemeldet("Is this tool running right now?"), "kein falscher Hinweis \"Läuft dieses Tool gerade?\" bei einem Sicherheitsstopp");
            pruefe(m2 && !da(w("/mnt/ext1/test/sicherung")), "NPXS-Kopie auf der M.2, nicht eingebunden: wie unter /data ganz gelöscht (1.7)");
        }
        /* Codex-Prüfung 562 (2): vollständige Bereinigung mit aktiver Einhänge-Abfrage - Sonys NPXS-Orte, die M.2-Kopie und die eingebundene
         * Kopie bleiben, ohne Rechteänderung */
        neu(true);
        kern_waehle_komplett(K, true, true);   /* Codex-Prüfung 563: mit M.2 und USB */
        ergebnis e2 = kern_fuehre_loeschung(K, nein, NULL);
        printf("ERG komplett Fehler=%d\n", e2.Fehler);
        struct stat st;
        pruefe(da(w("/user/download/NPXS40140/download0.dat")) && da(w("/user/appmeta/external/NPXS40140/param.json")) && da(w("/system_data/priv/appmeta/NPXS40001")),
               "vollständige Bereinigung mit Einhänge-Abfrage: Sonys NPXS-Orte bleiben");
        (void)st;
        pruefe(!da(w("/mnt/ext1/test/sicherung")), "vollständige Bereinigung: NPXS-Kopie auf der M.2 wie unter /data gelöscht (1.7)");
        pruefe(da(w("/user/data/orion2/system-apps/NPXS40001/param.json")) && lstat(w("/user/data/orion2"), &st) == 0 && (st.st_mode & 0777) == 0750
               && lstat(w("/user/data/orion2/system-apps/NPXS40001/param.json"), &st) == 0 && (st.st_mode & 0777) == 0644, "vollständige Bereinigung: eingebundene NPXS-Kopie bleibt, keine Rechte geändert");
    }
    else if (!strcmp(art, "unlesbar")) {     /* NEU 1.4 (#312, #211, #320): nicht lesbarer Unterordner im Ordner eines Programms */
        neu(true);
        K->melde = melde_sammeln;
        pruefe(!such_fehler, "Suche läuft");
        eintrag *b = NULL, *c = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false;
            for (int j = 0; j < f->Pfade.n; j++) { const char *p = f->Pfade.e[j];
                if (!strcmp(p, "/user/data/BrowserX")) b = f; if (!strcmp(p, "/user/av_contents/content_tmp/PPSA12999")) c = f; } }
        pruefe(b && !b->Gesperrt, "#312: Programm-Ordner unter /data mit nicht lesbarem Unterordner (wie BrowserPS5 \"web\") wird angeboten");
        pruefe(!geschuetzt("/user/data/BrowserX/web/geheim") && K->SCHUTZ.pfade.n >= 1, "#312: der nicht lesbare Unterordner ist nicht geschützt");
        if (b) b->Wahl = true;
        if (c) c->Wahl = true;
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        printf("ERG Fehler=%d Teilweise=%d (BrowserX %s, content_tmp %s)\n", e.Fehler, e.Teilweise, da(w("/user/data/BrowserX/index.html")) ? "steht" : "weg", c ? "gewählt" : "nicht angeboten");
        pruefe(!gemeldet("/user/data/BrowserX enthält Geschütztes"), "#312: kein Sicherheitsstopp \"enthält Geschütztes\" wegen des nicht lesbaren Unterordners - die Löschschicht entscheidet");
        /* G1 / Gegenprobe: außerhalb der Homebrew-Daten (hier Sonys Aufnahme-Zwischenordner) gilt ein nicht lesbarer Ordner weiter als geschützt */
        pruefe(da(w("/user/av_contents/content_tmp/PPSA12999/privat")) && (!c || gemeldet("PPSA12999 enthält Geschütztes")),
               "Gegenprobe außerhalb der Homebrew-Daten: nicht lesbarer Ordner bleibt, mit Sicherheitsstopp (falls angeboten)");
    }
    else if (!strcmp(art, "appusb")) {       /* NEU 1.4 (#312): die App an einem anderen Ort, den ihre Kachel nennt (mount.lnk) */
        neu(true);
        pruefe(!such_fehler, "Suche läuft");
        pruefe(geschuetzt("/mnt/usb0/homebrew/PSCL00001"), "#312: App laut Kachel auf dem USB-Laufwerk (mit Markierung) ist geschützt");
        pruefe(!kern_selbst_eigen(K, "/mnt/usb0/homebrew/PSCL00001"), "Codex-Prüfung 565 (2): ... aber nie Teil der Selbstentfernung");
        pruefe(!geschuetzt("/mnt/usb0/homebrew/FREMD00001") && !geschuetzt("/user/data/homebrew/PSCL00001"), "ohne Markierung nichts geschützt (fremde App, leerer fester Ort)");
        int f1 = kern_selbst_entfernen(K, true, true);
        pruefe(f1 == 0 && da(w("/mnt/usb0/homebrew/PSCL00001/eboot.bin")), "Selbstentfernung mit M.2 und USB: die App auf dem USB-Laufwerk bleibt");
    }
    else if (!strcmp(art, "appintern")) {    /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026): Apps unter /data/homebrew, Kachel über mount.lnk */
        neu(true);
        pruefe(!such_fehler, "Suche läuft");
        eintrag *ka = NULL, *sd = NULL, *hb = NULL, *sp = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) {
            if (!strcmp(f->Pfade.e[j], "/user/app/PSCL00001")) ka = f;
            if (!strcmp(f->Pfade.e[j], "/user/data/homebrew/PSCL00001")) sd = f;
            if (!strcmp(f->Pfade.e[j], "/user/app/HBAP00003")) hb = f;
            if (!strcmp(f->Pfade.e[j], "/user/app/SPIL00002")) sp = f; } }
        printf("INFO   Kachel %s Kat %d, Spieldatei %s Kat %d\n", ka ? "da" : "fehlt", ka ? ka->Kat : -1, sd ? "da" : "fehlt", sd ? sd->Kat : -1);
        pruefe(ka && ka->Gesperrt && ka->Kat == 6, "1.4: eigene Kachel (mount.lnk -> /data/homebrew, laut param.json eine App) steht unter Apps und bleibt gesperrt");
        pruefe(!sd || (sd->Gesperrt && sd->Kat == 6), "1.4: ... ihre Spieldatei-Zeile ebenso");
        pruefe(hb && !hb->Gesperrt && hb->Kat == 6, "1.4: fremde App unter /data/homebrew über mount.lnk steht unter Apps");
        pruefe(sp && sp->Kat == 1, "1.4: Gegenprobe: laut param.json ein Spiel - bleibt unter Spiele");
        if (sp) {   /* NEU 2.0 (#3200) */
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = f == sp; }
            MELD.n = 0; hook_n = vor_n = vor_zu_spaet = 0;
            K->melde = melde_sammeln; K->nach_anhalten = hook_test; K->vor_anhalten = hook_vor;
            mkdir(w("/user/data/shadowmount"), 0755);
            {   /* NEU 2.1 (Prüfung 814 P3-1): sind die installierten Spiele beim Schließen der Programme noch ausgeblendet, endet der Lauf ohne Löschen und ohne "Fehler" */
                K->nach_anhalten = hook_ende; ergebnis x = kern_fuehre_loeschung(K, nein, NULL); K->nach_anhalten = hook_test;
                pruefe(x.Abgebrochen && x.Fehler == 0 && !gemeldet("Lösche …") && da(w("/user/app/SPIL00002")), "2.1 (F-126): Ende vor dem Löschen - abgebrochen, kein Fehler, nichts gelöscht");
                MELD.n = 0; hook_n = vor_n = vor_zu_spaet = 0;
            }
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL); (void)e;
            pruefe(gemeldet("Halte ShadowMount an") && gemeldet("ShadowMount ist beendet"), "2.0 (#3200): ShadowMount-Spiel gewählt - ShadowMount wird angehalten");
            pruefe(vor_n >= 1 && vor_zu_spaet == 0, a_fmt(A0, "2.0 (#3200): das laufende Spiel wird VOR ShadowMount geschlossen (%d-mal gerufen, %d-mal zu spät)", vor_n, vor_zu_spaet));
            /* zweiter Versuch: ShadowMount ist aus, eine Einbindung hängt noch - Kraken Mount hat damit nichts zu tun */
            mkdir(w("/mnt/shadowmnt"), 0755); mkdir(w("/mnt/shadowmnt/SPIL00002_x"), 0755); mkdir(w("/mnt/shadowmnt/SPIL00002_x/da"), 0755); mkdir(w("/user/data/krakenmount"), 0755);
            int (*vorher)(const char *) = zugriff_prog_laeuft; zugriff_prog_laeuft = prog_aus;
            MELD.n = 0; rename(w("/user/data/shadowmount"), w("/user/data/sm_weg")); K->warte = warte_und_anlegen; WIEDER = NULL;
            kern_shadowmount_anhalten(K);
            zugriff_prog_laeuft = vorher; K->nach_anhalten = NULL; K->vor_anhalten = NULL;
            for (int i = 0; i < MELD.n; i++) puts(MELD.e[i]);
            pruefe(gemeldet("PS5 Cleanup hat ShadowMount schon beendet") && !gemeldet("Kraken"), "2.0 (#3200): zweiter Versuch nennt den wahren Grund, nicht Kraken Mount");
            /* Prüfung 762 P3-2: ShadowMount lief danach wieder - der Merker gilt nicht mehr, der Hinweis auf Kraken Mount kommt wieder */
            MELD.n = 0; zugriff_prog_laeuft = prog_an; kern_shadowmount_anhalten(K);
            MELD.n = 0; zugriff_prog_laeuft = prog_aus; kern_shadowmount_anhalten(K); zugriff_prog_laeuft = vorher;
            pruefe(gemeldet("Kraken Mount") && !gemeldet("schon beendet"), "2.0 (762 P3-2): lief ShadowMount danach wieder, gilt der alte Grund nicht mehr");
        }
    }
    else if (!strcmp(art, "c27")) {          /* NEU 1.0.6 (Codex-Prüfung 27) */
        neu(true);
        pruefe(!such_fehler, "Suche läuft trotz nicht lesbarem Ordner auf einem USB-Stick");
        eintrag *pl = NULL, *s0 = NULL, *el = NULL;
        const char *ZT = "/mnt/usb1/sehrtief"; for (int i = 0; i < 63; i++) ZT = a_fmt(A0, "%s/x", ZT);   /* NEU 1.0.10: die 64. Ebene */
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) {
            if (!strcmp(f->Pfade.e[j], "/mnt/ext1/payloads/liste.txt")) pl = f;
            if (!strcmp(f->Pfade.e[j], "/mnt/usb0/notiz.txt")) s0 = f;
            if (!strcmp(f->Pfade.e[j], "/mnt/usb0/ps5c.elf")) el = f; } }
        pruefe(pl && pl->Kat == 6 && pl->Ort == ORT_M2, "Homebrew-Ordner auf der M.2 (payloads): Bereich 6, Ort M.2");
        pruefe(s0 && !s0->Gesperrt && s0->NurEinzeln && s0->Ort == ORT_USB_LAUFWERK, "lesbarer USB-Stick: Eintrag nur einzeln wählbar");
        /* 1.0.6 Fix (da_Chris86 30.10.2026, Playden): ein nicht lesbarer (privater) Ordner sperrt nicht mehr den ganzen Stick -
         * er wird still übersprungen und bleibt geschützt (auch der Stick nie als Ganzes), der Rest ist einzeln wählbar */
        /* NEU 1.4 (#312): ein nicht lesbarer Ordner wird nicht mehr geschützt (die Löschschicht entscheidet beim Löschen) */
        pruefe(angeboten_frei("/mnt/usb1/datei.txt") && !geschuetzt("/mnt/usb1/kaputt") && !genau_angeboten("/mnt/usb1"),
               "USB-Stick mit privatem Ordner: übrige Dateien wählbar, privater Ordner nicht geschützt (#312), Stick nie als Ganzes");
        pruefe(K->SCHUTZ.unlesbar.n == 0 && K->SCHUTZ.zu_tief.n == 0, "seit #312: keine Liste nicht lesbarer Ordner mehr (die Suche gibt es nicht mehr)");
        /* NEU 1.0.10 (PS5-Test 11.11.2026, Playden/ProsperoEden): was die Suche nach Kopien nicht prüft (zu tief), wird nicht mehr gesperrt */
        pruefe(!h_hat(&K->SCHUTZ.zu_tief, "/mnt/usb1/tief/a/b/c/d/e/f/g") && !geschuetzt("/mnt/usb1/tief/a/b/c/d/e/f/g") && angeboten_frei("/mnt/usb1/tief/a/b/c/d/e/f/g/h/t.txt"),
               "8 Ebenen tief (wie Playdens Windows-Ordner): nicht gesperrt, die Datei darin wählbar");
        pruefe(K->SCHUTZ.zu_tief.n == 0 && !geschuetzt(ZT) && angeboten_frei(ZT) && angeboten_frei(a_fmt(A0, "%s/x/x/t.txt", ZT)),
               a_fmt(A0, "66 Ebenen tief (über der Suchtiefe 64): nicht gesperrt, nicht als zu tief vermerkt, wählbar (%d zu tief)", K->SCHUTZ.zu_tief.n));
        pruefe(K->SCHUTZ.diag.n == 0, a_fmt(A0, "seit #312: Protokoll-Liste (diag) leer (%d)", K->SCHUTZ.diag.n));
        {   /* Codex-Prüfung 71: zweite Suche, der private Ordner ist inzwischen lesbar - die Protokoll-Liste zeigt ihn nicht mehr */
            chmod(w("/mnt/usb1/kaputt"), 0755);
            kern_selbstschutz_ermitteln(K);
            pruefe(!h_hat(&K->SCHUTZ.diag, "/mnt/usb1/kaputt") && K->SCHUTZ.zu_tief.n == 0 && K->SCHUTZ.diag.n == 0,   /* Codex-Prüfung 72: sonst wäre nicht zurückgesetzt */
                   a_fmt(A0, "zweite Suche: Protokoll-Liste neu (%d Ordner, davon %d zu tief), alter Fund nicht mehr drin", K->SCHUTZ.diag.n, K->SCHUTZ.zu_tief.n));
            chmod(w("/mnt/usb1/kaputt"), 0);
        }
        pruefe(el && !el->Gesperrt, "seit #312: Kopie von PS5 Cleanup auf dem USB-Stick ist wählbar wie jede Datei");
        if (el) printf("  Text: %s\n", el->Text);
        pruefe(!angeboten("/user/appmeta/push_resource") && !angeboten("/system_data/priv/appmeta/push_resource") && !angeboten("/user/download/push_resource"),
               "Sony-Ordner ohne Spielnummer (push_resource) wird nicht angeboten (Nutzer-Protokoll 28.10.2026)");
        pruefe(!angeboten("/user/app/backup") && !angeboten("/user/patch/backup") && !angeboten("/user/license/fakeBackup.rif"),
               "Ordner ohne Spielnummer in app/patch und Lizenz-Ordner werden nicht angeboten (Codex-Prüfung 31)");
        pruefe(!kern_erlaubt(K, "/user/appmeta/push_resource") && !kern_erlaubt(K, "/user/app/backup") && kern_erlaubt(K, "/user/appmeta/addcont/PPSA12345/x"),
               "Schutzliste: unter app/appmeta nur Spielnummern erlaubt");
        {   /* NEU 1.0.6 (PS5-Test 28.10.2026): ISO mit Spielnummer = Spiel (Bereich 1), ohne Spielnummer = Rest (Bereich 5) */
            eintrag *iso1 = NULL, *iso2 = NULL;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) {
                if (!strcmp(f->Pfade.e[j], "/mnt/ext1/isos/DuckTales [BLES01969].iso")) iso1 = f;
                if (!strcmp(f->Pfade.e[j], "/mnt/ext1/isos/linux.iso")) iso2 = f; } }
            pruefe(iso1 && iso1->Kat == 1 && strstr(iso1->Text, "ISO") && iso2 && iso2->Kat == 5, "ISO mit Spielnummer in Bereich 1, Linux-ISO in Bereich 5");
        }
        pruefe(angeboten_frei("/mnt/usb0/user/k.elf"), "seit #312: Kopie von PS5 Cleanup im Ordner user eines USB-Sticks wählbar");
    }
    else if (!strcmp(art, "selbst")) {       /* NEU 1.0.6 (da_Chris86 28.10.2026): PS5 Cleanup entfernt sich am Ende selbst */
        neu(true);
        pruefe(!such_fehler, "Suche läuft");
        eintrag *ka = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], "/user/app/PSCL00001")) ka = f; }
        pruefe(!ka || ka->Gesperrt, "eigene Kachel PSCL00001 wird während des Laufs nicht zum Löschen angeboten");
        pruefe(kern_selbst_da(K, false, false), "eigene Dateien auf der internen SSD gefunden");
        int f1 = kern_selbst_entfernen(K, false, false);
        /* NEU 1.4 (#312): Kopien sind keine eigenen Orte mehr - sie gehen nur mit, wenn sie gewählt sind */
        pruefe(f1 == 0 && da(w("/user/data/pldmgr/local/ps5c/ps5c.elf")) && !da(w("/user/app/PSCL00001")), "intern: eigene Kachel entfernt, die Kopie (nicht gewählt) bleibt");
        pruefe(da(w("/mnt/ext1/meinordner/ohne_endung")), "M.2: die Kopie (nicht gewählt) bleibt");
        pruefe(da(w("/user/data/homebrew")) && da(w("/user/app")), "nur Eigenes entfernt (Elternordner bleiben)");
        int f2 = kern_selbst_entfernen(K, true, false);
        pruefe(f2 == 0 && da(w("/mnt/ext1/meinordner/ohne_endung")), "M.2 mit geleert: die Selbstentfernung fasst die Kopie nicht an (seit #312)");
    }
    else if (!strcmp(art, "testordner")) {   /* NEU 1.0.8 (Codex-Prüfung 74): Ordner der Test-Fassung - nie angeboten, nie gelöscht, auch nicht von der Selbstentfernung */
        datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
        K = kern_neu(zugriff_datei(&o)); K->melde = melde_log;
        sl_add(A0, &K->TEST_ORDNER, "/user/data/PS5-Cleanup-Test"); sl_add(A0, &K->TEST_ORDNER, "/mnt/usb0/PS5-Cleanup-Test"); sl_add(A0, &K->TEST_ORDNER, "/mnt/usb1/PS5-Cleanup-Test");
        such_fehler = 0;
        VERSUCHE { kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); kern_suche_funde(K); }
        FANGE { such_fehler = 1; such_text = a_kopie(A0, ausn_text); } ENDE_VERSUCHE;
        pruefe(!such_fehler, "Suche läuft");
        pruefe(!angeboten("/user/data/PS5-Cleanup-Test") && !angeboten("/mnt/usb0/PS5-Cleanup-Test"), "Ordner der Test-Fassung nicht angeboten (intern und USB-Laufwerk)");
        pruefe(!kern_erlaubt(K, "/user/data/PS5-Cleanup-Test") && !kern_erlaubt(K, "/user/data/PS5-Cleanup-Test/bild_0001.png") && !kern_erlaubt(K, "/mnt/usb0"),
               "nie löschbar: der Ordner, alles darin und ein Ordner darüber");
        pruefe(kern_erlaubt(K, "/user/data/irgendwas") && kern_erlaubt(K, "/user/data/PS5-Cleanup-Testx"), "andere Ordner wie bisher (auch mit ähnlichem Namen)");
        /* Codex-Prüfung 75: auf dem USB-Laufwerk (exFAT) ist groß/klein egal - "ps5-cleanup-test" ist derselbe Ordner */
        pruefe(!angeboten("/mnt/usb1/ps5-cleanup-test") && !kern_erlaubt(K, "/mnt/usb1/ps5-cleanup-test/bild_0002.png") && !kern_erlaubt(K, "/mnt/usb1/PS5-CLEANUP-TEST"),
               "auch in anderer Schreibweise (ps5-cleanup-test) nicht angeboten und nie löschbar");
        komplett();
        pruefe(da(w("/user/data/PS5-Cleanup-Test/mitschnitt.txt")) && da(w("/user/data/PS5-Cleanup-Test/ps5c.elf")) && da(w("/mnt/usb0/PS5-Cleanup-Test/bild_0001.png"))
               && da(w("/mnt/usb1/ps5-cleanup-test/bild_0002.png")),
               "vollständige Bereinigung: alles darin steht noch");
        int f1 = kern_selbst_entfernen(K, true, true);
        pruefe(da(w("/user/data/PS5-Cleanup-Test/ps5c.elf")) && !da(w("/user/data/pldmgr/local/ps5c/ps5c.elf")),
               a_fmt(A0, "Selbstentfernung: die Kopie im Test-Ordner bleibt, die andere eigene Kopie ist weg (%d Fehler gemeldet)", f1));
    }
    else if (!strcmp(art, "teilweise")) {    /* NEU 1.0.8 (Arbeitsplan 3.5): Freigeräumt bei teilweise gelöschtem Ordner, Hinweis "Tool läuft gerade" */
        neu(true);
        pruefe(!such_fehler, "Suche läuft");
        eintrag *z = NULL, *n = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->PfadeBasis.n == 1 && !strcmp(f->PfadeBasis.e[0], "/user/data/zftpd")) z = f; if (f->PfadeBasis.n == 1 && !strcmp(f->PfadeBasis.e[0], "/user/data/nanodns")) n = f; }
        pruefe(z && n && z->Kat == 6 && n->Kat == 6, "Daten-Ordner der Tools zftpd und nanoDNS gefunden (Apps)");
        if (z && n) {
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = f == z || f == n; }
            kern_ermittle_groessen(K);                /* wie der Ablauf vor dem Löschen (groesse_ermitteln) */
            K->melde = melde_sammeln; K->warte = warte_und_anlegen; WIEDER = w("/user/data/nanodns"); hook_n = 0; K->nach_anhalten = hook_test;
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
            printf("ERG Fehler=%d Frei=%lld Byte (zftpd vorher %lld, nanodns %lld)\n", e.Fehler, e.Frei.Bytes, z->Bytes, n->Bytes);
            pruefe(e.Fehler == 1 && da(w("/user/data/zftpd/fest/x.bin")) && !da(w("/user/data/zftpd/a.bin")), "zftpd nur teilweise gelöscht (eine Datei ließ sich nicht löschen)");
            pruefe(e.Frei.Bytes == 1000 + n->Bytes, a_fmt(A0, "Freigeräumt zählt das wirklich Gelöschte mit (%lld = 1000 von zftpd + %lld von nanoDNS)", e.Frei.Bytes, n->Bytes));
            /* NEU 1.0.10 (da_Chris86 14.11.2026 11:00): mit nach_anhalten wird ShadowMount auch dann angehalten, wenn nichts von ShadowMount gewählt ist */
            pruefe(hook_n == 1 && !gemeldet("Halte ShadowMount an"), a_fmt(A0, "vor jedem Löschen einmal Programme schließen (%d-mal); ShadowMount bleibt, wenn nichts von ihm gewählt ist", hook_n));
            pruefe(e.SmText && strstr(e.SmText, "neu laden"), "Hinweis am Ende: beendete Programme neu laden");
            K->nach_anhalten = NULL;
            pruefe(gemeldet("    davon gelöscht: "), "Protokoll: wie viel vom teilweise gelöschten Ordner weg ist");
            pruefe(gemeldet("Läuft dieses Tool gerade?"), "Protokoll: Hinweis, dass das Tool laufen könnte");
            pruefe(gemeldet(" ist gleich wieder da – das Tool läuft vermutlich gerade"), "Protokoll: gelöschter Tool-Ordner gleich wieder da - Hinweis");
            /* NEU 1.1 (Bestandsaufnahme 14.11.2026): bisher nur ein Hinweis - ohne den zftpd-Fehler stand oben "alles Ausgewählte ist gelöscht" */
            pruefe(gemeldet("    wieder da: ") && gemeldet("/user/data/nanodns"), "Protokoll: welcher Ordner wieder da ist (2.1)");
            pruefe(e.Teilweise == 1 && gemeldet("  TEILWEISE   "), a_fmt(A0, "gelöschter Tool-Ordner gleich wieder da: zählt als TEILWEISE (%d)", e.Teilweise));
        }
    }
    else if (!strcmp(art, "messen")) {   /* NEU 2.0 (GitHub #12, Prüfung 762): Zeitmessung der Zugriffe - Namen vom USB-Laufwerk nie im Text */
        setenv("TEST_LISTE_WARTEN_MS", "600", 1);
        datei_optionen o = { .wurzel = W, .sortiert = true, .test_hier = "." };
        zugriff *z = zugriff_datei(&o); arena *a = arena_neu(); kdliste kl; char t[1200], alles[4000] = "";
        z->liste(z, a, "/mnt/usb0", &kl);   /* vor zugriff_messen: zählt nicht */
        zugriff_messen(true); pruefe(zugriff_mess_summe() == 0 && !zugriff_mess_zeile(0, t, sizeof t), "Messen: beginnt bei null");
        z->liste(z, a, "/mnt/usb0/Max.Mustermann", &kl); z->liste(z, a, "/user/data", &kl);
        const unsigned char *d; size_t n; z->kopf(z, a, "/mnt/usb0/Max.Mustermann/Geheimer Film.exfat", 16, &d, &n);
        zugriff_messen(false); z->liste(z, a, "/user/data", &kl);
        pruefe(zugriff_mess_summe() >= 1100 && zugriff_mess_zeile(0, t, sizeof t) && strstr(t, "USB: Ordner lesen 1 ") && strstr(t, "intern: Ordner lesen 1 ") && strstr(t, "Dateianfang lesen 1 "),
               a_fmt(A0, "Messen: je Speicher und Art gezählt, davor und danach nicht (%s)", t));
        for (int i = 1; zugriff_mess_zeile(i, t, sizeof t); i++) { strncat(alles, t, sizeof alles - strlen(alles) - 2); strcat(alles, "|"); }
        pruefe(strstr(alles, "/mnt/usb0/…") && strstr(alles, "/user/data") && !strstr(alles, "Muster") && !strstr(alles, "Max"), a_fmt(A0, "Messen: lange Zugriffe genannt, vom USB-Laufwerk kein Name (%s)", alles));
        z->schliessen(z);
    }
    else if (!strcmp(art, "u17")) {          /* Spiel auf der USB-Erweiterung gilt als installiert */
        neu(schutz);
        pruefe(!such_fehler, "Suche läuft");
        const char *teile[] = { "/user/appmeta/PPSA88888", "/system_data/priv/appmeta/PPSA88888", "/user/system/share/PPSA88888", "/user/license/fakeEP0000-PPSA88888.rif", NULL };
        int an = 0; for (int i = 0; teile[i]; i++) if (angeboten(teile[i])) { an++; printf("INFO angeboten: %s\n", teile[i]); }
        /* 1.0.6 (da_Chris86 28.10.2026): USB wie M.2 - das Spiel steht in Bereich 1 mit Ort USB, Kachel-Infos/Share/Lizenz gehen mit ihm */
        eintrag *g = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Ort == ORT_ERW && ist_teil(f, "Spiel")) g = f; }
        printf("INFO %s\n", g ? g->Text : "-");
        pruefe(g && g->Kat == 1 && !strncmp(g->Text, "Erweiterter Speicher – ", strlen("Erweiterter Speicher – ")) && angeboten("/mnt/ext0/user/app/PPSA88888"), "USB-Spiel steht in Bereich 1, Ort USB vorne (1.0.6)");
        pruefe(an == 4, a_fmt(A0, "Kachel, Infos, Share-Einstellung und Lizenz gehören zum USB-Spiel (%d von 4)", an));
        if (schutz) {
            kern_waehle_komplett(K, true, false);
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
            printf("ERG Fehler=%d\n", e.Fehler);
            bool alle = da(w("/mnt/ext0/user/app/PPSA88888")); for (int i = 0; teile[i]; i++) if (!da(w(teile[i]))) alle = false;
            pruefe(alle, "vollständige Bereinigung \"USB behalten\": alles vom USB-Spiel steht noch");
            neu(schutz);
            komplett();
            bool weg = !da(w("/mnt/ext0/user/app/PPSA88888")); for (int i = 0; teile[i]; i++) if (da(w(teile[i]))) weg = false;
            pruefe(weg, "vollständige Bereinigung \"USB auch leeren\": das USB-Spiel samt Kachel-Infos, Share und Lizenz ist weg");
        }
    }
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
