/* PS5 Cleanup - Test Sichern und Wiederherstellen, Kern (kern_sicherung.c) - NEU 1.9 (16.12.2026) */
#include "../../app/ps4tr_ersetzen.h"
#include "../../kern/kern.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <string.h>

#ifndef VORLAGE_19
#define VORLAGE_19 "../echt/vorlage_sicherung_1.9"
#endif
static int fehler = 0;
static void pruefe(bool ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }

static eintrag *e_neu(arena *a, int kat, int ort, const char *p1, const char *p2)
{
    eintrag *f = a_hole(a, sizeof *f);
    f->Kat = kat; f->Ort = ort;
    if (p1) sl_add(a, &f->PfadeBasis, p1);
    if (p2) sl_add(a, &f->PfadeBasis, p2);
    return f;
}
static si_datei dt(const char *p, long long g, char z, long long zeit)
{
    si_datei d; memset(&d, 0, sizeof d);
    d.pfad = p; d.groesse = g; d.zeit = zeit; d.modus = 0700; d.uid = 0; d.gid = 0;
    memset(d.sha256, z, 64); d.sha256[64] = 0;
    return d;
}

/* ---- NEU 1.9 (Schritt B): Dateibefehle der Zugriffsschicht (kern/zugriff_sicherung.c) auf einem Testbaum ---- */
#include "../../kern/zugriff.h"
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

/* E-2912-09: erfundene Konten - keine echten Namen und IDs in Tests */
static const char *t_kname(const char *k) { return !strcmp(k, "1a2b3c4d") ? "Testname_A" : !strcmp(k, "2a2b3c4d") ? "Testname B" : NULL; }
static const char *t_kid(arena *a, const char *k) { (void)a; return !strcmp(k, "1a2b3c4d") ? "0123456789abcdef" : NULL; }
static bool ohne_gleich(const char *t, const char *soll) { char *o = kern_ohne_identitaet(t); bool ok = !strcmp(o ? o : t, soll); if (!ok) printf("     \"%s\" -> \"%s\"\n", t, o ? o : "(unverändert)"); free(o); return ok; }
static void schreib(const char *p, const char *inhalt) { FILE *f = fopen(p, "wb"); if (f) { fputs(inhalt, f); fclose(f); } }
static char *lies_alles(arena *a, const char *p) { FILE *f = fopen(p, "rb"); if (!f) return NULL; char *b = a_hole(a, 4096); size_t n = fread(b, 1, 4095, f); fclose(f); b[n] = 0; return b; }
static const char *P2(arena *a, const char *x, const char *y) { char t[2] = { ZS_TRENNER, 0 }; return VERB(a, x, t, y); }
static const char *P3(arena *a, const char *x, const char *y, const char *z) { char t[2] = { ZS_TRENNER, 0 }; return VERB(a, x, t, y, t, z); }

static void dateibefehle(arena *a)
{
    const char *home = getenv("HOME");
    const char *W = VERB(a, home ? home : ".", "/ps5c-test/sich/w");
    char cmd[600]; snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/user/home/1/savedata/CUSA1' '%s/mnt/usb0' '%s/system'", W, W, W, W);
    if (system(cmd) != 0) { pruefe(false, "Testbaum anlegen"); return; }
    const char *inhalt = "Spielstand 12345";
    schreib(VERB(a, W, "/user/home/1/savedata/CUSA1/data.bin"), inhalt);
    chmod(VERB(a, W, "/user/home/1/savedata/CUSA1/data.bin"), 0640);
    setenv("SICH_OHNE_BESITZER", "1", 1);   /* am PC ohne Verwalterrechte: Besitzer nicht setzen */
    datei_optionen o; memset(&o, 0, sizeof o); o.wurzel = W; o.test_einspielungen = true;
    zugriff *z = zugriff_datei(&o);
    unsigned char sh[32]; char hex[65]; kern_sha256(inhalt, strlen(inhalt), sh); for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", sh[i]);

    antwort r = z->befehl(z, a, BEF_STAT_FRAGE, "/user/home/1/savedata/CUSA1/data.bin");
    pruefe(r.code == 200 && !strncmp(r.text, "200 f 16 640 ", 13), "STAT? einer Datei: Größe und Rechte");
    pruefe(z->befehl(z, a, BEF_STAT_FRAGE, "/user/home/1/savedata/CUSA1/fehlt").code == 550, "STAT? nicht da: 550");
    r = z->befehl(z, a, BEF_SHA_FRAGE, "/user/home/1/savedata/CUSA1/data.bin");
    pruefe(r.code == 200 && strstr(r.text, hex), "SHA? = kern_sha256 (stückweise gerechnet)");

    const char *abl = "/mnt/usb0/PS5-Cleanup-Sicherung/k1/e/0001/data.bin";
    r = z->befehl(z, a, BEF_SICHERN_DATEI, P2(a, "/user/home/1/savedata/CUSA1/data.bin", abl));
    pruefe(r.code == 200 && !strncmp(r.text, "200 16 ", 7) && strstr(r.text, hex) && strstr(r.text, " 640 "), "gesichert: Größe, Prüfsumme, Rechte zurückgemeldet");
    const char *kopie = lies_alles(a, VERB(a, W, abl));
    pruefe(kopie && !strcmp(kopie, inhalt), "Kopie in der Ablage stimmt");
    pruefe(access(VERB(a, W, abl, ".ps5c"), F_OK) != 0, "keine Zwischendatei liegen geblieben");
    pruefe(z->befehl(z, a, BEF_SICHERN_DATEI, P2(a, "/user/home/1/savedata/CUSA1/data.bin", "/mnt/usb0/anders/data.bin")).code == 550, "Ablage außerhalb von PS5-Cleanup-Sicherung: abgelehnt");
    pruefe(z->befehl(z, a, BEF_SICHERN_DATEI, P2(a, "/user/home/1/savedata/CUSA1/data.bin", "/mnt/usb0/PS5-Cleanup-Sicherung/../x")).code == 550, "Ablage mit .. : abgelehnt");
    pruefe(z->befehl(z, a, BEF_SICHERN_DATEI, P2(a, "/user/home/1/savedata/CUSA1/data.bin", "/user/home/1/x")).code == 550, "Ablage auf der Konsole: abgelehnt");
    if (symlink(VERB(a, W, "/user/home/1/savedata/CUSA1/data.bin"), VERB(a, W, "/user/home/1/savedata/CUSA1/link.bin")) != 0) pruefe(false, "Verknüpfung anlegen");
    pruefe(z->befehl(z, a, BEF_SICHERN_DATEI, P2(a, "/user/home/1/savedata/CUSA1/link.bin", "/mnt/usb0/PS5-Cleanup-Sicherung/k1/l.bin")).code == 550, "Verknüpfung als Quelle: abgelehnt");
    pruefe(z->befehl(z, a, BEF_SICHERN_DATEI, P2(a, "/user/home/1/savedata/CUSA1", "/mnt/usb0/PS5-Cleanup-Sicherung/k1/o")).code == 550, "Ordner als Quelle: abgelehnt");

    /* zurückholen in einen neuen Ordner */
    r = z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, "/user/home/1/savedata/CUSA2", "750 0 0"));
    struct stat st;
    pruefe(r.code == 200 && stat(VERB(a, W, "/user/home/1/savedata/CUSA2"), &st) == 0 && S_ISDIR(st.st_mode) && (st.st_mode & 0777) == 0750, "Ordner angelegt, Rechte gesetzt");
    pruefe(z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, "/user/home/1/savedata/CUSA2", "700 0 0")).code == 200 && stat(VERB(a, W, "/user/home/1/savedata/CUSA2"), &st) == 0 && (st.st_mode & 0777) == 0750, "vorhandener Ordner bleibt, wie er ist");
    {   /* Prüfung 776 P3-3/P3-4: Ordner über dem Eintrag - Sonys Ordner entstehen und stehen in der Antwort, unbekannte und Verknüpfungen nie, nichts bleibt halb liegen */
        #define KT "/user/home/1b2c3d4e"
        (void)!system(VERB(a, "mkdir -p '", W, KT "' '", W, "/user/woanders'"));
        r = z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, KT "/trophy2/nobackup/data/NPWR1", "750 0 0"));
        pruefe(r.code == 200 && strstr(r.text, " ab " KT "/trophy2") && !strstr(r.text, " ab " KT "/trophy2/"), "fehlende Sony-Ordner angelegt, der oberste steht in der Antwort");
        r = z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, KT "/trophy2/nobackup/data/NPWR2", "750 0 0"));
        pruefe(r.code == 200 && !strstr(r.text, " ab "), "Ordner darüber schon da: keiner genannt");
        pruefe(z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, KT "/savedata/unbekannt/x/CUSA1", "750 0 0")).code == 550 && stat(VERB(a, W, KT "/savedata"), &st) != 0, "unbekannter Ordner im Konto: nicht angelegt, der Ordner darüber geht wieder weg");
        if (symlink(VERB(a, W, "/user/woanders"), VERB(a, W, KT "/trophy")) != 0) pruefe(false, "Verknüpfung anlegen");
        pruefe(z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, KT "/trophy/data/NPWR1", "750 0 0")).code == 550 && stat(VERB(a, W, "/user/woanders/data"), &st) != 0, "Verknüpfung auf dem Weg: nichts dahinter angelegt");
        (void)!system(VERB(a, "rm -rf '", W, KT "' '", W, "/user/woanders'"));
        #undef KT
    }
    {   /* Prüfung 705 P2-2: Rechte eines eben angelegten Ordners am Ende setzen - nur erlaubte Orte, nur Ordner */
        pruefe(z->befehl(z, a, BEF_ZURUECK_ORDNER, P2(a, "/user/home/1/savedata/CUSA3", "777 0 0")).code == 200, "Ordner für ZURUECK-RECHTE angelegt");
        antwort rr = z->befehl(z, a, BEF_ZURUECK_RECHTE, P2(a, "/user/home/1/savedata/CUSA3", "700 0 0"));
        pruefe(rr.code == 200 && stat(VERB(a, W, "/user/home/1/savedata/CUSA3"), &st) == 0 && (st.st_mode & 0777) == 0700, "ZURUECK-RECHTE: Rechte wie gesichert gesetzt");
        pruefe(z->befehl(z, a, BEF_ZURUECK_RECHTE, P2(a, "/system/x", "700 0 0")).code == 550, "ZURUECK-RECHTE außerhalb der Rückhol-Bereiche: abgelehnt");
        pruefe(z->befehl(z, a, BEF_ZURUECK_RECHTE, P2(a, "/user/home/1/savedata/CUSA2/fehlt", "700 0 0")).code == 550, "ZURUECK-RECHTE auf etwas, das kein Ordner ist: abgelehnt");
        chmod(VERB(a, W, "/user/home/1/savedata/CUSA3"), 0755);
    }
    const char *meta = a_fmt(a, "640 0 0 1700000000 %s", hex);
    r = z->befehl(z, a, BEF_ZURUECK_DATEI, P3(a, abl, "/user/home/1/savedata/CUSA2/data.bin", meta));
    const char *zurueck = lies_alles(a, VERB(a, W, "/user/home/1/savedata/CUSA2/data.bin"));
    pruefe(r.code == 200 && zurueck && !strcmp(zurueck, inhalt), "Datei zurückgeholt, Inhalt stimmt");
    pruefe(stat(VERB(a, W, "/user/home/1/savedata/CUSA2/data.bin"), &st) == 0 && (st.st_mode & 0777) == 0640 && st.st_mtime == 1700000000, "Rechte und Zeit wie gesichert");
    const char *falsch = "640 0 0 1700000000 0000000000000000000000000000000000000000000000000000000000000000";
    pruefe(z->befehl(z, a, BEF_ZURUECK_DATEI, P3(a, abl, "/user/home/1/savedata/CUSA2/neu.bin", falsch)).code == 550
           && access(VERB(a, W, "/user/home/1/savedata/CUSA2/neu.bin"), F_OK) != 0 && access(VERB(a, W, "/user/home/1/savedata/CUSA2/neu.bin.ps5c"), F_OK) != 0, "falsche Prüfsumme: nichts zurückgeholt, nichts liegen geblieben");
    pruefe(z->befehl(z, a, BEF_ZURUECK_DATEI, P3(a, abl, "/system/x.bin", meta)).code == 550 && access(VERB(a, W, "/system/x.bin"), F_OK) != 0, "zurück in einen Systembereich: abgelehnt");
    pruefe(z->befehl(z, a, BEF_ZURUECK_DATEI, P3(a, "/user/home/1/savedata/CUSA1/data.bin", "/user/home/1/savedata/CUSA2/y.bin", meta)).code == 550, "Quelle nicht in der Ablage: abgelehnt");
    pruefe(z->befehl(z, a, BEF_ZURUECK_DATEI, P2(a, abl, "/user/home/1/savedata/CUSA2/y.bin")).code == 550, "ohne Rechte/Prüfsumme: abgelehnt");

    /* erlaubte Orte */
    pruefe(zugriff_sicherung_ablage_ok("/mnt/usb0/PS5-Cleanup-Sicherung/a") && zugriff_sicherung_ablage_ok("/mnt/ext1/PS5-Cleanup-Sicherung/a/b"), "Ablage USB und M.2 erlaubt");
    pruefe(!zugriff_sicherung_ablage_ok("/mnt/usb/PS5-Cleanup-Sicherung/a") && !zugriff_sicherung_ablage_ok("/mnt/usb0/PS5-Cleanup-Sicherung/")
           && !zugriff_sicherung_ablage_ok("/mnt/usb0/PS5-Cleanup-Sicherung/a/./b") && !zugriff_sicherung_ablage_ok("/data/PS5-Cleanup-Sicherung/a"), "Ablage sonst nicht");
    pruefe(zugriff_sicherung_zurueck_ok("/user/home/1/savedata/X") && zugriff_sicherung_zurueck_ok("/user/trophy/conf/NPWR1_00") && zugriff_sicherung_zurueck_ok("/data/x"), "Zurück in Datenbereiche erlaubt");
    pruefe(!zugriff_sicherung_zurueck_ok("/system_data/priv/mms/app.db") && !zugriff_sicherung_zurueck_ok("/user/home/") && !zugriff_sicherung_zurueck_ok("/user/home/1/../../system/x")
           && !zugriff_sicherung_zurueck_ok("/user/app/CUSA1/eboot.bin"), "Zurück in System, Wurzel, .. oder Spiele: nein");
    pruefe(zugriff_sicherung_zurueck_ok("/user/app/PSUP00001") && zugriff_sicherung_zurueck_ok("/user/app/PSUP00001/sce_sys/param.json") && zugriff_sicherung_zurueck_ok("/user/app/PSUP00001/ps5upload.lnk")
           && !zugriff_sicherung_zurueck_ok("/user/app/PSUP00001/app.pkg") && !zugriff_sicherung_zurueck_ok("/user/app/PSUP00001/app.json")
           && !zugriff_sicherung_zurueck_ok("/user/app/psup00001/sce_sys/param.json") && !zugriff_sicherung_zurueck_ok("/user/app/PSUP00001/")
           && !zugriff_sicherung_zurueck_ok("/user/app/PSUP00001/../x"), "Tool-Kachel: Dateien in /user/app/<Kennung> ja, Sonys App-Dateien nein (20.12.2026)");
    pruefe(zugriff_sicherung_db_ok("spielstand", "/system_data/savedata_prospero/1a1a1a1a/db/user/savedata.db") && zugriff_sicherung_db_ok("spielstand", "/system_data/savedata/1a1a1a1a/db/user/savedata.db")
           && zugriff_sicherung_db_ok("aufnahme", "/system_data/priv/mms/av_content.db"), "Sonys Listen für Spielstände und Aufnahmen erlaubt");
    pruefe(!zugriff_sicherung_db_ok("spielstand", "/system_data/priv/mms/app.db") && !zugriff_sicherung_db_ok("aufnahme", "/system_data/savedata/1a1a1a1a/db/user/savedata.db")
           && !zugriff_sicherung_db_ok("spielstand", "/system_data/savedata/1a1a1a/db/user/savedata.db") && !zugriff_sicherung_db_ok("x", "/system_data/priv/mms/av_content.db"), "andere Listen oder Arten: nein");
    pruefe(zugriff_sicherung_db_ok("aufnahme@1a1a1a1a", "/system_data/priv/mms/av_content.db") && !zugriff_sicherung_db_ok("aufnahme@1a1a1a", "/system_data/priv/mms/av_content.db")
           && !zugriff_sicherung_db_ok("aufnahme@../../..", "/system_data/priv/mms/av_content.db") && !zugriff_sicherung_db_ok("aufnahme@1a1a1a1a", "/system_data/priv/mms/app.db")
           && !zugriff_sicherung_db_ok("spielstand@1a1a1a1a", "/system_data/savedata/1a1a1a1a/db/user/savedata.db"), "2.0: Aufnahme mit Kennung des Kontos erlaubt, alles andere nicht");
    pruefe(z->befehl(z, a, BEF_DB_ZEILEN_FRAGE, P3(a, "spielstand", "/system_data/priv/mms/app.db", "CUSA1")).code == 550, "DB-ZEILEN? auf app.db: abgelehnt");
    pruefe(z->befehl(z, a, BEF_DB_EINTRAGEN, P3(a, "aufnahme", "/system_data/priv/mms/av_content.db", "/x")).code == 550, "DB-EINTRAGEN ohne Zeilen: abgelehnt");
    {   /* NEU 2.1 (Prüfungen 802/803): Liste und Zusammenfassung ersetzen - beide oder keine */
        char o[200], ln[240], li[240], sn[240], zu[240], sa[240], c[900]; snprintf(o, sizeof o, "ersetzen_%d", (int)getpid());
        snprintf(ln, sizeof ln, "%s/trophy.img.ps5c", o); snprintf(li, sizeof li, "%s/trophy.img", o); snprintf(sn, sizeof sn, "%s/trpsummary.dat.ps5c", o); snprintf(zu, sizeof zu, "%s/trpsummary.dat", o); snprintf(sa, sizeof sa, "%s/trpsummary.dat.ps5c_alt", o);
        #define VORHER(x) do { snprintf(c, sizeof c, "rm -rf %s; mkdir %s; echo LNEU > %s; echo LALT > %s; echo SNEU > %s; echo SALT > %s; echo SALT > %s; %s", o, o, ln, li, sn, zu, sa, x); (void)!system(c); } while (0)
        #define STEHT(p, x) (snprintf(c, sizeof c, "[ \"$(cat %s 2>/dev/null)\" = %s ]", p, x), system(c) == 0)
        VORHER("true"); pruefe(ps4tr_ersetzen(ln, li, sn, zu, sa) == 0 && STEHT(li, "LNEU") && STEHT(zu, "SNEU"), "Ersetzen: beide neu");
        VORHER("true"); pruefe(ps4tr_ersetzen(ln, li, NULL, zu, sa) == 0 && STEHT(li, "LNEU") && STEHT(zu, "SALT"), "Ersetzen ohne erspielte Trophäen: die Zusammenfassung bleibt");
        VORHER("true"); unlink(sn); pruefe(ps4tr_ersetzen(ln, li, sn, zu, sa) == 1 && STEHT(li, "LALT") && STEHT(zu, "SALT"), "Zusammenfassung geht nicht: nichts geändert");
        VORHER("true"); unlink(ln); pruefe(ps4tr_ersetzen(ln, li, sn, zu, sa) == 1 && STEHT(li, "LALT") && STEHT(zu, "SALT"), "Liste geht nicht: die alte Zusammenfassung kommt zurück");
        VORHER("true"); unlink(ln); unlink(sa); pruefe(ps4tr_ersetzen(ln, li, sn, zu, sa) == 2 && STEHT(li, "LALT"), "auch das Zurücknehmen geht nicht: ehrliche Antwort");
        snprintf(c, sizeof c, "rm -rf %s", o); (void)!system(c);
        #undef VORHER
        #undef STEHT
    }
    {   /* NEU 1.9 B3: Eintrag eines PS4-Spiels in der Spiele-Liste holen / wieder eintragen (am PC über PS4TR, PS4TR_EINTRAG) */
        const char *tr = "/user/home/1a1a1a1a/trophy/data/NPWR07614_00", T[2] = { ZS_TRENNER, 0 };
        setenv("PS4TR", "ok", 1); setenv("PS4TR_EINTRAG", "0300", 1);
        r = z->befehl(z, a, BEF_PS4TR_EINTRAG_FRAGE, tr);
        pruefe(r.code == 200 && strcmp(r.text, "200 0300") == 0, "PS4TR-EINTRAG? liefert den Eintrag");
        #define ABG(x) z->befehl(z, a, BEF_PS4TR_ABGLEICH, x)
        r = ABG("1a1a1a1a weg NPWR07614_00,NPWR05254_00"); pruefe(r.code == 200 && !strcmp(r.text, "200 2 0"), a_fmt(a, "PS4TR-ABGLEICH: zwei Spiele (%s)", r.text));
        pruefe(ABG("1a1a1a1a").code == 550 && ABG("1a1a1a1a weg").code == 550 && ABG("1a1a1a1a weg ").code == 550 && ABG("1a1a1a1a weg NPWR07614_00,").code == 550 && ABG("1a1a1a1a weg sce_trop").code == 550
               && ABG("1a1a1a1a weg NPWR07614_0/").code == 550 && ABG("../a1a1a stand NPWR07614_00").code == 550 && ABG("1a1a1a1a putz NPWR07614_00").code == 550 && ABG("1a1a1a1a alles NPWR07614_00").code == 550, "PS4TR-ABGLEICH: falsches Konto, falsche Liste, fremder Auftrag - abgelehnt");
        pruefe(ABG("1a1a1a1a alles -").code == 200 && z->befehl(z, a, BEF_PS4TR_LAGE_FRAGE, "1a1a1a1a").code == 200 && z->befehl(z, a, BEF_PS4TR_LAGE_FRAGE, "1a1a1a1a/x").code == 550, "PS4TR-ABGLEICH alles, PS4TR-LAGE?: nur ein Konto");
        pruefe(z->befehl(z, a, BEF_PS4TR_EINTRAG_FRAGE, "/user/home/1a1a1a1a/trophy/data/sce_trop").code == 550, "anderer Ordner: abgelehnt");
        setenv("PS4TR", "belegt", 1); pruefe(ABG("1a1a1a1a stand NPWR07614_00").code == 550, "Trophäen geöffnet: abgelehnt"); setenv("PS4TR", "ok", 1);
        zugriff *zs = zugriff_sim(z);
        pruefe(zs->befehl(zs, a, BEF_PS4TR_ABGLEICH, "1a1a1a1a stand NPWR07614_00").code == 200, "Simulation: PS4TR-ABGLEICH nur auf dem Papier");
        pruefe(zs->befehl(zs, a, BEF_PS4TR_EINTRAG_FRAGE, tr).code == 200, "Simulation: PS4TR-EINTRAG? fragt echt");
        #undef ABG
        unsetenv("PS4TR"); unsetenv("PS4TR_EINTRAG");
        /* NEU 1.9 B4: PKG-App aus der Sicherung - am PC nicht eingebaut bzw. falscher Pfad abgelehnt */
        r = z->befehl(z, a, BEF_PKG_INSTALL, VERB(a, "/user/app/CUSA12345/app.pkg", T, "CUSA12345"));
        pruefe(r.code == 550 || r.code == 502, "PKG-INSTALL von außerhalb der Sicherung: abgelehnt");
        r = z->befehl(z, a, BEF_PKG_INSTALL, VERB(a, "/mnt/usb0/PS5-Cleanup-Sicherung/x/CUSA12345/app.pkg", T, "CUSA54321"));
        pruefe(r.code == 550 || r.code == 502, "PKG-INSTALL mit falscher Kennung: abgelehnt");
        r = zs->befehl(zs, a, BEF_PKG_INSTALL, VERB(a, "/mnt/usb0/PS5-Cleanup-Sicherung/x/CUSA12345/app.pkg", T, "CUSA12345"));
        pruefe(r.code == 200, "Simulation: PKG-INSTALL nur auf dem Papier");
        /* Prüfung 710 P1-1: der Ort, an den das Zurückholen eine app.pkg aus dem Archiv holt, muss die echte Prüfung bestehen */
        r = z->befehl(z, a, BEF_PKG_INSTALL, VERB(a, "/mnt/usb0/PS5-Cleanup-Sicherung/PS5-x/staende/laeuft_pkg/CUSA12345/app.pkg", T, "CUSA12345"));
        pruefe(r.code != 550, a_fmt(a, "PKG-INSTALL aus dem Archiv-Holplatz: Pfad erlaubt (%s)", r.text ? r.text : ""));
    }
    pruefe(kern_sicherung_pfad("/mnt/usb0/PS5-Cleanup-Sicherung") && kern_sicherung_pfad("/mnt/ext1/PS5-Cleanup-Sicherung/x/inhalt.json")
           && !kern_sicherung_pfad("/mnt/usb0/PS5-Cleanup-Sicherung2") && !kern_sicherung_pfad("/mnt/usb0") && !kern_sicherung_pfad("/data/PS5-Cleanup-Sicherung"),
           "Ordner der Sicherung erkannt (und nur der)");
    unsetenv("SICH_OHNE_BESITZER");
}

/* 2.1 (F-116): "nur diese Spiele bleiben" über den Abgleich (kern_trpuser_abgleich) - weg = um so viel sinkt die Summe je Stufe, fehlen = Genannte, die nicht in der Liste stehen */
static int liste_nur(unsigned char *d, size_t n, const char *const *b, int bn, int weg[4], size_t *nn, const char **g, int *fehlen)
{
    ps4tr_spiel s[16]; static char np[16][13]; int sn = 0, aend[4], f = 0;
    for (int i = 0; i < 16 && kern_trpuser_name(d, n, i, np[i]); i++) { bool da = false; for (int k = 0; k < bn; k++) da = da || !strcmp(b[k], np[i]); if (!da) s[sn++] = (ps4tr_spiel){ .npwr = np[i] }; }
    const int weg_n = sn; for (int k = 0; k < bn; k++) s[sn++] = (ps4tr_spiel){ .npwr = b[k], .da = true };
    const int r = kern_trpuser_abgleich(d, n, n, s, sn, false, aend, nn, g);
    for (int k = weg_n; k < sn; k++) f += !s[k].drin;
    if (weg) for (int i = 0; i < 4; i++) weg[i] = -aend[i];
    if (fehlen) *fehlen = f;
    return r;
}
int main(void)
{
    arena *a = arena_neu();
    /* -- was gesichert werden kann -- */
    pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, 1, ORT_INTERN, "/user/app/CUSA00001", NULL), true), "Spiele nie");
    {   eintrag *tk = e_neu(a, 6, ORT_INTERN, "/user/app/PSUP00001", NULL); tk->Art = ART_TOOL_KACHEL; tk->Kachel = true;
        eintrag *sk = e_neu(a, 6, ORT_INTERN, "/user/app/PPSA99999", "/user/appmeta/PPSA99999"); sk->Art = ART_SM_KACHEL; sk->Kachel = true;
        pruefe(kern_sicherung_sicherbar(NULL, tk, true), "Tool-Kachel wird gesichert (20.12.2026)");
        pruefe(!kern_sicherung_sicherbar(NULL, sk, true), "ShadowMount-Kachel nicht (trägt ShadowMount selbst ein)"); }
    {   /* NEU 1.9 (19.12.2026, "ergänzen, nicht ersetzen"): Spiele aus der Liste des Gesamtzählers streichen */
        unsigned char d[0xE0 + 3 * 0x110]; memset(d, 0, sizeof d);
        #define S32(p, v) do { unsigned char *q_ = (p); unsigned v_ = (v); q_[0] = (unsigned char)(v_ >> 24); q_[1] = (unsigned char)(v_ >> 16); q_[2] = (unsigned char)(v_ >> 8); q_[3] = (unsigned char)v_; } while (0)
        S32(d, 0xB4D2A85Fu); S32(d + 4, 0x00010000u); S32(d + 8, 2);
        S32(d + 0x30, 0x200); S32(d + 0x34, 0x60); S32(d + 0x3C, 1); S32(d + 0x44, 0x70);          /* Verzeichnis: Art 0x200 bei 0x70 */
        S32(d + 0x50, 0x300); S32(d + 0x54, 0x100); S32(d + 0x5C, 3); S32(d + 0x64, 0xE0);         /* Art 0x300: 3 Spiele ab 0xE0 */
        S32(d + 0x70, 0x200); S32(d + 0x70 + 0x30, 3); S32(d + 0x70 + 0x50, 3);
        const char *np[3] = { "NPWR05254_00", "NPWR13863_00", "NPWR09525_00" };
        int tr[3][4] = { { 0, 0, 1, 3 }, { 0, 0, 0, 0 }, { 0, 1, 0, 2 } };
        for (int j = 0; j < 3; j++) {
            unsigned char *e = d + 0xE0 + j * 0x110; S32(e, 0x300); S32(e + 4, 0x100); memcpy(e + 0x10, np[j], 12);
            for (int s = 0; s < 4; s++) S32(e + 0xB0 + 4 * s, (unsigned)tr[j][s]);
        }
        int sum[4] = { 0, 1, 1, 5 }; for (int s = 0; s < 4; s++) S32(d + 0x70 + 0x40 + 4 * s, (unsigned)sum[s]);
        unsigned char k1[sizeof d]; memcpy(k1, d, sizeof d);
        const char *gq = NULL; size_t nn = 0; int weg4[4];
        #define L32(p) ((unsigned)(p)[0] << 24 | (unsigned)(p)[1] << 16 | (unsigned)(p)[2] << 8 | (p)[3])
        #define Z4(p, a_, b_, c_, d_) (L32((p) + 0xB0) == (a_) && L32((p) + 0xB4) == (b_) && L32((p) + 0xB8) == (c_) && L32((p) + 0xBC) == (d_))   /* Gesamtzähler je Stufe */
        const char *b1[] = { "NPWR05254_00" };
        int rq = liste_nur(k1, sizeof d, b1, 1, weg4, &nn, &gq, NULL);
        unsigned char e1[0x110];
        pruefe(rq == 2 && nn == 0xE0 + 0x110 && Z4(k1, 0, 0, 1, 3) && weg4[1] == 1 && weg4[2] == 0 && weg4[3] == 2, "Liste kürzen: 2 Spiele gestrichen, Summen um ihre Trophäen gesenkt");
        pruefe(kern_trpuser_eintrag(k1, nn, "NPWR05254_00", e1, sizeof e1, &gq) == 1 && kern_trpuser_eintrag(k1, nn, "NPWR09525_00", e1, sizeof e1, &gq) == 0, "Liste kürzen: Driveclub bleibt, Heavy Rain ist weg, Liste bleibt lesbar");
        memcpy(k1, d, sizeof d);
        const char *b2[] = { "NPWR05254_00", "NPWR13863_00", "NPWR09525_00" };
        pruefe(liste_nur(k1, sizeof d, b2, 3, weg4, &nn, &gq, NULL) == 0 && nn == sizeof d && !memcmp(k1, d, sizeof d), "Liste kürzen: alle behalten - nichts geändert");
        memcpy(k1, d, sizeof d);
        const char *b5[] = { "NPWR05254_00", "NPWR99999_00" };
        int fl5 = -1;
        pruefe(liste_nur(k1, sizeof d, b5, 2, weg4, &nn, &gq, &fl5) == 2 && fl5 == 1, "Liste kürzen (P2-1): behaltenes Spiel fehlt in der Liste -> fehlen=1");
        memcpy(k1, d, sizeof d);   /* nach dem veraendernden b5-Test wieder auf den Ausgangsstand */
        const char *b3[] = { "NPWR99999_00" };
        pruefe(liste_nur(k1, sizeof d, b3, 1, weg4, &nn, &gq, NULL) == 3 && nn == 0xE0 && Z4(k1, 0, 0, 0, 0) && kern_trpuser_anzahl(k1, nn) == 0, "Liste kürzen (F-113): keines bleibt - leere Liste, alle Zähler 0");
        memcpy(k1, d, sizeof d);
        const char *b4[] = { "NPWR13863_00", "NPWR09525_00" };
        pruefe(liste_nur(k1, sizeof d, b4, 2, weg4, &nn, &gq, NULL) == 1 && Z4(k1, 0, 1, 0, 2)
               && kern_trpuser_eintrag(k1, nn, "NPWR09525_00", e1, sizeof e1, &gq) == 1, "Liste kürzen: erstes Spiel gestrichen, die anderen rücken nach");
        /* NEU 2.1 (F-094; #3431, #3590/#3591, #3647, #3794, #3862; da_Chris86 1.1.2027 09:33): Sonys Zähler passen auf manchen Konsolen nicht zu ihrer eigenen Liste.
         * Sichern, Löschen und Zurückholen gehen trotzdem: gerechnet wird nur das eine Spiel, die Abweichung bleibt stehen - so macht es die PS5 selbst (.44, 1.1.2027) */
        {   unsigned char sv[sizeof d + 0x110] = { 0 }, kz[sizeof d + 0x110] = { 0 }, h0[sizeof d + 0x110] = { 0 }; int fl9 = -1, ab[4]; size_t n3 = 0;
            const char *b9[] = { "NPWR99999_00", "NPWR05254_00", "NPWR13863_00", "NPWR09525_00" };
            static const struct { const char *was; unsigned z1, z2, su[4]; } AB[9] = {
                { "stimmt alles", 3, 3, { 0, 1, 1, 5 } },            { "erster Spiele-Zähler höher", 7, 3, { 0, 1, 1, 5 } },   { "zweiter Spiele-Zähler niedriger", 3, 1, { 0, 1, 1, 5 } },
                { "Summe Bronze höher", 3, 3, { 0, 1, 1, 9 } },      { "alles höher (wie #3590)", 7, 5, { 0, 1, 4, 9 } },      { "Summe zu klein für das Spiel", 3, 3, { 0, 1, 1, 2 } },
                { "erster Zähler leer", 0, 3, { 0, 1, 1, 5 } },      { "zweiter Zähler leer", 3, 0, { 0, 1, 1, 5 } },          { "Gesamtzähler ganz leer", 0, 0, { 0, 0, 0, 0 } } };
            #define MINUS(x, y) ((x) > (y) ? (x) - (y) : 0u)
            for (int q = 0; q < 9; q++) {
                const char *w = AB[q].was; memcpy(h0, d, sizeof d); S32(h0 + 0x70 + 0x30, AB[q].z1); S32(h0 + 0x70 + 0x50, AB[q].z2); for (int s = 0; s < 4; s++) S32(h0 + 0xB0 + 4 * s, AB[q].su[s]);
                /* lesen und unverändert zurücklegen */
                memcpy(kz, h0, sizeof d); memset(e1, 0, sizeof e1); gq = NULL; rq = kern_trpuser_eintrag(kz, sizeof d, "NPWR05254_00", e1, sizeof e1, &gq);
                pruefe(rq == 1 && !gq && !memcmp(e1, d + 0xE0, sizeof e1) && !memcmp(kz, h0, sizeof d), a_fmt(a, "F-094 %s: Eintrag zum Sichern ist lesbar (%d, %s)", w, rq, gq ? gq : "-"));
                pruefe(kern_trpuser_eintrag(kz, sizeof d, "NPWR99999_00", e1, sizeof e1, &gq) == 0 && kern_trpuser_anzahl(kz, sizeof d) == 3, a_fmt(a, "F-094 %s: fremdes Spiel steht nicht drin, Zahl der Spiele aus der Liste", w));
                gq = NULL; rq = liste_nur(kz, sizeof d, b9 + 1, 3, weg4, &nn, &gq, &fl9);
                pruefe(rq == 0 && !gq && nn == sizeof d && fl9 == 0 && !(weg4[0] | weg4[1] | weg4[2] | weg4[3]) && !memcmp(kz, h0, sizeof d), a_fmt(a, "F-094 %s: alle Spiele zurückgeholt - die Liste kommt unverändert zurück (%d, %s)", w, rq, gq ? gq : "-"));
                gq = NULL; rq = liste_nur(kz, sizeof d, b9, 4, weg4, &nn, &gq, &fl9); pruefe(rq == 0 && fl9 == 1, a_fmt(a, "F-094 %s: ein zurückgeholtes Spiel fehlt in der Liste - das wird gemeldet", w));
                /* löschen: nur dieses Spiel geht ab, nie unter 0, die anderen Einträge bleiben Byte für Byte */
                memcpy(kz, h0, sizeof d); gq = NULL; memset(ab, 0xFF, sizeof ab); rq = kern_trpuser_austragen(kz, sizeof d, "NPWR05254_00", ab, &nn, &gq);
                pruefe(rq == 1 && !gq && nn == sizeof d - 0x110 && ab[0] == 0 && ab[1] == 0 && ab[2] == 1 && ab[3] == 3 && L32(kz + 0x5C) == 2 && L32(kz + 0x70 + 0x30) == MINUS(AB[q].z1, 1u) && L32(kz + 0x70 + 0x50) == MINUS(AB[q].z2, 1u)
                       && Z4(kz, AB[q].su[0], AB[q].su[1], MINUS(AB[q].su[2], 1u), MINUS(AB[q].su[3], 3u)) && !memcmp(kz + 0xE0, d + 0xE0 + 0x110, 2 * 0x110), a_fmt(a, "F-094 %s: Löschen zieht nur dieses Spiel ab, die Abweichung bleibt (%d, %s)", w, rq, gq ? gq : "-"));
                /* zurückholen: danach steht der Zähler wieder wie vorher (außer dort, wo beim Löschen bei 0 Schluss war) */
                memcpy(sv, kz, sizeof sv); gq = NULL; rq = kern_trpuser_eintragen(kz, nn, sizeof kz, d + 0xE0, 0x110, ab, &n3, &gq); const bool null = AB[q].su[3] < 3 || !AB[q].z1 || !AB[q].z2;
                pruefe(rq == 1 && !gq && n3 == sizeof d && ab[3] == 3 && !memcmp(kz + n3 - 0x110, d + 0xE0, 0x110) && (null || !memcmp(kz, h0, 0xE0)) && L32(kz + 0x70 + 0x30) == L32(sv + 0x70 + 0x30) + 1 && L32(kz + 0xBC) == L32(sv + 0xBC) + 3,
                       a_fmt(a, "F-094 %s: danach wieder eingetragen - nur dieses Spiel kommt dazu (%d, %s)", w, rq, gq ? gq : "-"));
                memcpy(sv, kz, sizeof sv); gq = NULL; rq = kern_trpuser_eintragen(kz, sizeof d, sizeof kz, d + 0xE0, 0x110, NULL, &nn, &gq);   /* Prüfung 801 P2 */
                pruefe(rq == 0 && !gq && nn == sizeof d && !memcmp(kz, sv, sizeof d), a_fmt(a, "801 P2 %s: das Spiel steht schon in der Liste - nichts zu tun, kein Fehler (%d, %s)", w, rq, gq ? gq : "-"));
                /* NEU 2.1 (F-100): das Spiel wurde seitdem gestartet und steht leer in der Liste - der gesicherte Eintrag ersetzt ihn, nur der Unterschied wird gerechnet */
                {   unsigned char leer[0x110]; memcpy(leer, d + 0xE0, sizeof leer); for (int s = 0; s < 4; s++) S32(leer + 0xB0 + 4 * s, 0); S32(leer + 0x90, 77);
                    memcpy(kz, h0, sizeof d); memcpy(kz + 0xE0, leer, sizeof leer); S32(kz + 0xB8, MINUS(AB[q].su[2], 1u)); S32(kz + 0xBC, MINUS(AB[q].su[3], 3u)); memcpy(sv, kz, sizeof sv); gq = NULL;
                    rq = kern_trpuser_eintragen(kz, sizeof d, sizeof d, d + 0xE0, 0x110, ab, &nn, &gq);
                    pruefe(rq == 1 && !gq && nn == sizeof d && ab[0] == 0 && ab[2] == 1 && ab[3] == 3 && !memcmp(kz + 0xE0, d + 0xE0, 3 * 0x110) && L32(kz + 0x70 + 0x30) == AB[q].z1 && L32(kz + 0xBC) == L32(sv + 0xBC) + 3 && L32(kz + 0x5C) == 3, a_fmt(a, "F-100 %s: leerer Eintrag durch den gesicherten ersetzt (%d, %s)", w, rq, gq ? gq : "-"));
                    rq = kern_trpuser_eintragen(kz, sizeof d, sizeof d, leer, 0x110, ab, &nn, &gq); pruefe(rq == 1 && ab[3] == -3 && !memcmp(kz, sv, sizeof d), a_fmt(a, "F-100 %s: zurück auf den älteren Stand - Zähler genau wie vorher (%d)", w, rq)); }
                /* Gesamtzähler aus der Sicherung, nur ein Teil der Spiele kommt zurück */
                memcpy(kz, h0, sizeof d); gq = NULL; rq = liste_nur(kz, sizeof d, b1, 1, weg4, &nn, &gq, NULL);
                pruefe(rq == 2 && !gq && nn == 0xE0 + 0x110 && weg4[1] == 1 && weg4[2] == 0 && weg4[3] == 2 && L32(kz + 0x70 + 0x30) == MINUS(AB[q].z1, 2u) && L32(kz + 0x70 + 0x50) == MINUS(AB[q].z2, 2u) && Z4(kz, AB[q].su[0], MINUS(AB[q].su[1], 1u), AB[q].su[2], MINUS(AB[q].su[3], 2u)),
                       a_fmt(a, "F-094 %s: Kürzen zieht nur die gestrichenen Spiele ab (%d, %s)", w, rq, gq ? gq : "-"));
            }
            /* 2.1 (F-116): auch das letzte Spiel geht - die Liste ist danach leer wie nach dem Anmelden eines Kontos, auch wenn die Zähler vorher nicht stimmten */
            for (int q = 0; q < 2; q++) {
                memcpy(kz, d, sizeof d); liste_nur(kz, sizeof d, b1, 1, NULL, &nn, &gq, NULL); if (q) { S32(kz + 0x70 + 0x30, 4); S32(kz + 0xBC, 9); } gq = NULL;
                rq = kern_trpuser_austragen(kz, nn, "NPWR05254_00", ab, &n3, &gq);
                pruefe(rq == 1 && !gq && n3 == 0xE0 && ab[3] == 3 && Z4(kz, 0, 0, 0, 0) && kern_trpuser_anzahl(kz, n3) == 0, a_fmt(a, "F-116: das letzte PS4-Spiel geht%s, danach ist die Liste leer (%d)", q ? " (Zähler wichen ab)" : "", rq)); }
            /* Prüfung 801 P3: unsinnig hohe Werte - dort stehen keine Zähler: gerechnet wird nicht, keiner setzt sie auf 0; sichern geht */
            static const struct { const char *was; int stelle; unsigned wert; } HO[4] = { { "Gold", 0x70 + 0x44, 0x7FFFFFFF }, { "erster Zähler", 0x70 + 0x30, 0xFFFFFFFFu }, { "zweiter Zähler", 0x70 + 0x50, 0xFFFFFFFFu }, { "Trophäen eines Spiels", 0xE0 + 0x110 + 0xBC, 100001 } };
            for (int q = 0; q < 4; q++) { unsigned char f8[0x110]; memcpy(f8, d + 0xE0, sizeof f8); f8[0x14] = '7'; memcpy(h0, d, sizeof d); S32(h0 + HO[q].stelle, HO[q].wert);
                memcpy(kz, h0, sizeof d); const char *g1 = NULL, *g2 = NULL, *g3 = NULL; int w1 = kern_trpuser_austragen(kz, sizeof d, "NPWR05254_00", ab, &nn, &g1); bool u1 = !memcmp(kz, h0, sizeof d);
                int w2 = kern_trpuser_eintragen(kz, sizeof d, sizeof kz, f8, sizeof f8, NULL, &nn, &g2); bool u2 = !memcmp(kz, h0, sizeof d);
                int w3 = liste_nur(kz, sizeof d, b1, 1, weg4, &nn, &g3, NULL); bool u3 = !memcmp(kz, h0, sizeof d);
                pruefe(w1 == -1 && w2 == -1 && w3 == -1 && u1 && u2 && u3 && g1 && g2 && g3 && !strpbrk(g1, "0123456789"), a_fmt(a, "801 P3 %s unsinnig hoch: überall abgelehnt, nichts geändert (%d %d %d, %s)", HO[q].was, w1, w2, w3, g1 ? g1 : "-"));
                pruefe(kern_trpuser_eintrag(kz, sizeof d, "NPWR05254_00", e1, sizeof e1, &gq) == 1, a_fmt(a, "801 P3 %s: sichern geht", HO[q].was)); }
            /* der Aufbau muss weiter stimmen */
            memcpy(kz, d, sizeof d); S32(kz + 0x70 + 0x30, 7); S32(kz + 0xE0 + 0x110, 0x301); pruefe(kern_trpuser_eintrag(kz, sizeof d, "NPWR05254_00", e1, sizeof e1, &gq) == -1 && kern_trpuser_anzahl(kz, sizeof d) == -1, "F-094 Gegenprobe: falscher Eintrag in der Liste - abgelehnt");
            memcpy(kz, d, sizeof d); S32(kz + 0x70, 0x201); pruefe(kern_trpuser_eintrag(kz, sizeof d, "NPWR05254_00", e1, sizeof e1, &gq) == -1, "F-094 Gegenprobe: Zählerblock ohne seine Kennung - abgelehnt");
            memcpy(kz, d, sizeof d); memcpy(kz + 0xE0 + 0x110 + 0x10, "NPWR05254_00", 12); pruefe(kern_trpuser_eintrag(kz, sizeof d, "NPWR05254_00", e1, sizeof e1, &gq) == -1, "F-094 Gegenprobe: Spiel doppelt in der Liste - abgelehnt");
            pruefe(kern_trpuser_eintrag(d, sizeof d - 1, "NPWR05254_00", e1, sizeof e1, &gq) == -1, "F-094 Gegenprobe: abgeschnittene Liste - abgelehnt");
            /* leer heißt: keine Spiele UND alle Zähler 0 - sonst könnte eine Liste mit Spielen als leer ersetzt werden */
            memcpy(kz, d, 0xE0); S32(kz + 0x5C, 0); pruefe(kern_trpuser_anzahl(kz, 0xE0) == -1, "F-094: keine Spiele, aber Zähler gefüllt - gilt nicht als leer");
            S32(kz + 0x70 + 0x30, 0); S32(kz + 0x70 + 0x50, 0); for (int s = 0; s < 4; s++) S32(kz + 0x70 + 0x40 + 4 * s, 0); pruefe(kern_trpuser_anzahl(kz, 0xE0) == 0, "F-094 Gegenprobe: wirklich leer");
        }
        /* NEU 2.1 (da_Chris86 31.12.2026: "sowas muss vorher passieren"): die ganze Lage der Liste in einer Zeile - schon die erste Meldung muss die Ursache zeigen */
        bool lg = false; const char *lt;
        memcpy(k1, d, sizeof d); lt = kern_trpuser_lage(a, k1, sizeof d, sum, &lg); pruefe(lg && lt && !strstr(lt, "höher") && !memcmp(k1, d, sizeof d), a_fmt(a, "Lage: bekannte Liste ist gut (%s)", lt));
        lt = kern_trpuser_lage(a, k1, sizeof d, NULL, &lg); pruefe(strstr(lt, "Zusammenfassung nicht lesbar") != NULL, a_fmt(a, "Lage: ohne Zusammenfassung steht das da (%s)", lt));
        /* der zweite Zähler führt nur Spiele mit einer Markierung (Feld 70 Bit 4): genau das muss dastehen */
        S32(k1 + 0x70 + 0x50, 1); for (int j = 0; j < 3; j++) S32(k1 + 0xE0 + j * 0x110 + 0x70, j ? 0x10000 : 0x10010);
        lt = kern_trpuser_lage(a, k1, sizeof d, sum, &lg);
        pruefe(!lg && strstr(lt, "zweiter Spiele-Zähler niedriger als die Liste, er zählt genau die Spiele mit Feld 70 Bit 4") != NULL, a_fmt(a, "Lage: Markierung, die den zweiten Zähler erklärt (%s)", lt));
        /* die Trophäen-Summe ohne die Spiele mit einer Markierung */
        memcpy(k1, d, sizeof d); S32(k1 + 0xE0 + 0x74, 1); for (int s = 0; s < 4; s++) S32(k1 + 0x70 + 0x40 + 4 * s, (unsigned)(sum[s] - tr[0][s]));
        lt = kern_trpuser_lage(a, k1, sizeof d, sum, &lg);
        pruefe(!lg && strstr(lt, "Trophäen-Summe: Platin gleich, Gold gleich, Silber niedriger, Bronze niedriger") && strstr(lt, "Feld 74 leer") && strstr(lt, "Zusammenfassung wie die Spiele zusammen"), a_fmt(a, "Lage: Summe ohne markierte Spiele (%s)", lt));
        memcpy(k1, d, sizeof d); S32(k1 + 0x70 + 0x4C, 8); lt = kern_trpuser_lage(a, k1, sizeof d, sum, &lg); pruefe(!lg && strstr(lt, "Bronze höher") && !strstr(lt, " 8") && !strstr(lt, " 5"), a_fmt(a, "Lage: Trophäen-Zahlen stehen nie da (%s)", lt));
        memcpy(k1, d, sizeof d); int sw2[4] = { 0, 1, 1, 4 }; lt = kern_trpuser_lage(a, k1, sizeof d, sw2, &lg); pruefe(!lg && strstr(lt, "Zusammenfassung anders als beide"), a_fmt(a, "Lage: nur die Zusammenfassung weicht ab (%s)", lt));
        memcpy(k1, d, sizeof d); k1[3] ^= 1; lt = kern_trpuser_lage(a, k1, sizeof d, sum, &lg); pruefe(!lg && strstr(lt, "unbekannt"), a_fmt(a, "Lage: fremder Kopf (%s)", lt));
        lt = kern_trpuser_lage(a, d, 0x20, sum, &lg); pruefe(!lg && strstr(lt, "zu kurz"), "Lage: zu kurze Datei");
        /* jede Stelle abgeschnitten: nie über das Ende lesen - die Liste endet genau vor einer gesperrten Speicherseite */
        {   size_t pg = (size_t)sysconf(_SC_PAGESIZE); unsigned char *sp = mmap(NULL, 2 * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); bool gl = false;
            if (sp == MAP_FAILED || mprotect(sp + pg, pg, PROT_NONE) != 0) pruefe(false, "Lage: gesperrte Seite nicht bekommen");
            else { for (size_t z = 1; z < sizeof d; z++) { memcpy(sp + pg - z, d, z); lg = false; (void)kern_trpuser_lage(a, sp + pg - z, z, sum, &lg); if (lg) gl = true; } munmap(sp, 2 * pg); pruefe(!gl, "Lage: keine abgeschnittene Liste gilt als gut, nie über das Ende gelesen"); }
        }
        /* NEU 2.1: jeder abgelehnte Schritt wird gemerkt - gewöhnliche Antworten nicht, gleiche nur einmal, eigene Ordnernamen auf dem Laufwerk nie */
        sitzung_lesefehler_leeren();
        #define AB(b, p, c, t) sitzung_ablehnung_merken(b, p, (antwort){ c, t, 0 })
        AB(BEF_STAT_FRAGE, "/user/x", 550, "550 no"); AB(BEF_FREI_FRAGE, "/mnt/usb0", 550, "550 weg"); AB(BEF_ORT_FRAGE, NULL, 502, "502 no"); AB(BEF_DELE, "/user/x", 550, "550 no"); AB(BEF_DELE, "/user/x", 250, "250 ok"); AB(BEF_DELE, "/user/y", 550, "550 No such file or directory");
        pruefe(sitzung_lesefehler_gesamt() == 0, "Ablehnungen: gewöhnliche Antworten stehen nicht im Protokoll");
        AB(BEF_DELE, "/user/data/x", 550, "550 Operation not permitted"); AB(BEF_DELE, "/user/data/x", 550, "550 Operation not permitted");
        AB(BEF_RMD, "/mnt/usb0/Urlaub Anna/Spiele", 550, "550 Directory not empty"); AB(BEF_PKG_INSTALL, "/user/trophy/NPWR1\x1f" "00AABB", 550, "550 Zähler passen nicht\nzweite Zeile");
        pruefe(sitzung_lesefehler_gesamt() == 3 && sitzung_lesefehler_gleich() == 1, "Ablehnungen: jede einmal, gleiche gezählt");
        pruefe(!strcmp(sitzung_lesefehler_zeile(0), "DELE /user/data/x -> 550 Operation not permitted"), sitzung_lesefehler_zeile(0));
        pruefe(!strstr(sitzung_lesefehler_zeile(1), "Anna") && strstr(sitzung_lesefehler_zeile(1), "/mnt/usb0") && strstr(sitzung_lesefehler_zeile(1), "Directory not empty"), sitzung_lesefehler_zeile(1));
        pruefe(!strstr(sitzung_lesefehler_zeile(2), "AABB") && !strchr(sitzung_lesefehler_zeile(2), 0x1f) && !strstr(sitzung_lesefehler_zeile(2), "zweite"), sitzung_lesefehler_zeile(2));
        sitzung_lesefehler_leeren(); AB(BEF_DELE, "/mnt/usb0/Urlaub Anna/x.elf", 550, "550 Permission denied [Schritt: Löschen: Datei entfernen /mnt/usb0/Urlaub Anna/x.elf: Permission denied]");   /* Prüfung 799 P3 */
        AB(BEF_RMDA, "/user/data/tool", 550, "550 Permission denied [Schritt: Löschen: ansehen alt.txt: Permission denied (Tiefe 2, 5 Namen, in /user/data/tool/x)]");
        AB(BEF_RMDA, "/mnt/usb0/A/Urlaub Anna", 550, "550 Permission denied [Schritt: Ziel ansehen Urlaub Anna: Permission denied]"); AB(BEF_RMDA, "/mnt/usb1/A/Urlaub Anna", 550, "550 Permission denied [Aufruf: openat(/mnt/usb1/A, Urlaub Anna) = -1, errno 13]");   /* Prüfung 800 P3 */
        pruefe(!strstr(sitzung_lesefehler_zeile(2), "Anna") && strstr(sitzung_lesefehler_zeile(2), "[Schritt: Ziel …]") && !strstr(sitzung_lesefehler_zeile(3), "Anna") && strstr(sitzung_lesefehler_zeile(3), "550 Permission denied"), a_fmt(a, "Ablehnungen: auch kein bloßer Name (%s | %s)", sitzung_lesefehler_zeile(2), sitzung_lesefehler_zeile(3)));
        pruefe(!strstr(sitzung_lesefehler_zeile(0), "Anna") && strstr(sitzung_lesefehler_zeile(0), "550 Permission denied [Schritt: Löschen") && strstr(sitzung_lesefehler_zeile(1), "in /user/data/tool/x)]"), a_fmt(a, "Ablehnungen: Namen vom USB-Laufwerk auch nicht im Grund (%s)", sitzung_lesefehler_zeile(0)));
        {   /* Prüfung 799 P3: englische Technik-Zeile - Pfade und Namen bleiben, wie sie sind */
            struct { const char *de, *en; } te[] = {
                { "   DELE x -> 550 Permission denied [Schritt: Löschen: Datei entfernen /mnt/usb0/Filme von Opa/Ziel bei 5 von 6.elf: Permission denied]", "   DELE x -> 550 Permission denied [step: delete: remove file /mnt/usb0/Filme von Opa/Ziel bei 5 von 6.elf: Permission denied]" },
                { "a (550 Permission denied [Schritt: Löschen: ansehen y: Permission denied (Tiefe 2, 5 Namen, in /user/data/Stelle von da)])", "a (550 Permission denied [step: delete: look at y: Permission denied (depth 2, 5 names, in /user/data/Stelle von da)])" },
                { "x -> 550 Test [Schritt: Prüfen: Ordner lesen /user/data/a b (Tiefe 1): Permission denied]", "x -> 550 Test [step: check: read folder /user/data/a b (depth 1): Permission denied]" },
                { "x -> 550 a [Schritt: Löschen: ansehen Lesefehler 2 von 3.log: Permission denied (Tiefe 2, 5 Namen, in /user/data/x)]", "x -> 550 a [step: delete: look at Lesefehler 2 von 3.log: Permission denied (depth 2, 5 names, in /user/data/x)]" },   /* Prüfung 800 P3 */
                { "x -> 550 a [Schritt: Löschen: Datei entfernen /mnt/usb0/Spiel [EU] 1 von 2, Teil bei 3.pkg: Permission denied]", "x -> 550 a [step: delete: remove file /mnt/usb0/Spiel [EU] 1 von 2, Teil bei 3.pkg: Permission denied]" },
                { "x -> 550 a [Schritt: Löschen: Ordner lesen privater Ordner (Tiefe 3): Permission denied]", "x -> 550 a [step: delete: read folder private folder (depth 3): Permission denied]" },
                { "x -> 550 Permission denied [Aufruf: openat(/user/data/Stand 1 von 2, Teil bei 3) = -1, errno 13: Permission denied]", "x -> 550 Permission denied [call: openat(/user/data/Stand 1 von 2, Teil bei 3) = -1, errno 13: Permission denied]" },   /* Prüfung 801 P3 */
                { "x -> 551 Sony hat angenommen, 1 von 2 Zusatzinhalt(en) stehen nach 30 s aber noch in Sonys Liste", "x -> 551 Sony accepted, 1 of 2 add-on(s) are still in Sony's list after 30 s" } };
            for (size_t i = 0; i < sizeof te / sizeof *te; i++) { char *o = kern_technik_en(te[i].de); pruefe(o && !strcmp(o, te[i].en), a_fmt(a, "Technik auf Englisch: %s", o ? o : "-")); free(o); }
            const char *nie[] = { "  deleted   Filme 500 von Opa bei Ziel nicht da", "  gelöscht   Wiedergabe 450 Stück", "Verknüpfung nicht da" };
            for (size_t i = 0; i < sizeof nie / sizeof *nie; i++) { char *o = kern_technik_en(nie[i]); pruefe(!o, a_fmt(a, "keine Antwort in der Zeile - nichts übersetzt (%s)", o ? o : nie[i])); free(o); }
        }
        sitzung_lesefehler_leeren(); AB(BEF_PS4TR_FREI_FRAGE, "9f9f9f9f", 550, "550 geöffnet"); AB(BEF_RMD, "/user/home/9f9f9f9f/trophy", 550, "550 Directory not empty");
        for (int i = 0; i < 2; i++) { char *o = kern_ohne_identitaet(sitzung_lesefehler_zeile(i)); pruefe(o && !strstr(o, "9f9f9f9f"), a_fmt(a, "Ablehnungen: Kontonummer nie im Protokoll (%s)", o ? o : "-")); free(o); }
        sitzung_lesefehler_leeren();
        #undef AB
        #undef S32
    }
    {   /* NEU 1.9 (19.12.2026): unter Spiele nur Homebrew-Teile - Web-Zwischenspeicher, PKG, Spiel nie; Programm-Ordner nur mit Prüfung am Speicher */
        eintrag *w = e_neu(a, 1, ORT_INTERN, "/system_data/httpcache/nobackup/PPSA01234", NULL); w->Art = ART_TOOL_DATEN;
        eintrag *d = e_neu(a, 1, ORT_INTERN, "/user/data/lantern-miner", NULL); d->Art = ART_TOOL_DATEN;
        eintrag *s = e_neu(a, 1, ORT_INTERN, "/user/data/homebrew/PPSA58001", NULL); s->Art = ART_SM_DATEI; s->HatGroesse = true; s->Bytes = 1000;
        eintrag *p = e_neu(a, 1, ORT_INTERN, "/user/data/spiel.pkg", NULL); p->Art = ART_PAKET_DATEI;
        pruefe(!kern_sicherung_sicherbar(NULL, w, false), "Spiele: Web-Zwischenspeicher nicht");
        pruefe(kern_sicherung_sicherbar(NULL, d, false), "Spiele: Einstellungen einer Homebrew ja");
        pruefe(!kern_sicherung_sicherbar(NULL, s, false), "Spiele: Programm-Ordner ohne Prüfung am Speicher nicht (nicht raten)");
        pruefe(!kern_sicherung_sicherbar(NULL, p, false), "Spiele: PKG-Datei nicht");
    }
    pruefe(kern_sicherung_sicherbar(NULL, e_neu(a, 2, ORT_INTERN, "/user/home/1/savedata/CUSA00001", NULL), false), "Spielstand ja");
    {   static const char *const ZP[7] = { 0, 0, 0, "/user/home/1a1a1a1a/trophy2/nobackup/data/NPWR1", "/user/av_contents/photo/NPXS40087/CUSA00001", "/user/data/x", "/user/data/homebrew/x" };
        for (int k = 3; k <= 6; k++) pruefe(kern_sicherung_sicherbar(NULL, e_neu(a, k, ORT_INTERN, ZP[k], NULL), false), "Bereiche 3-6 ja"); }
    /* E-2912-02 (29.12.2026): was beim Zurückholen nie angeboten wird, wird auch nicht gesichert */
    for (int k = 2; k <= 6; k++) pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, k, ORT_INTERN, "/user/x", NULL), false), "E-2912-02: Ort, an den nichts zurückkommt - nicht sichern");
    pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, 5, ORT_INTERN, "/user/catalog_downloader/appmeta/PPSA01280", NULL), false), "E-2912-02: Store-Bildercache nicht");
    { eintrag *l = e_neu(a, 4, ORT_INTERN, "/user/av_contents/photo/NPXS40087/CUSA00001", NULL); l->OhneDatei = true; pruefe(!kern_sicherung_sicherbar(NULL, l, false), "E-2912-02: leerer Aufnahmen-Ordner nicht"); }
    pruefe(kern_sicherung_sicherbar(NULL, e_neu(a, 5, ORT_INTERN, "/user/data/x", "/user/x"), false), "E-2912-02: ein Teil davon kommt zurück - ja");
    pruefe(kern_sicherung_sicherbar(NULL, e_neu(a, 6, ORT_M2, "/mnt/ext1/mein-ordner", NULL), false), "eigener Ordner auf der M.2 wie in 1.9: ja (Prüfung 776 P3-1)");
    pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, 7, ORT_INTERN, "/user/download/PPSA01650", NULL), false), "Jailbreak nicht ohne Wunsch");
    pruefe(kern_sicherung_sicherbar(NULL, e_neu(a, 7, ORT_INTERN, "/user/download/PPSA01650", NULL), true), "Jailbreak mit Wunsch");
    pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, 2, ORT_ERW, "/mnt/ext1/x", NULL), false), "schon auf USB: nein");
    pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, 2, ORT_USB_LAUFWERK, "/mnt/usb0/x", NULL), false), "auf dem Stick: nein");
    pruefe(!kern_sicherung_sicherbar(NULL, e_neu(a, 2, ORT_INTERN, NULL, NULL), false), "ohne Pfad: nein");
    pruefe(!kern_sicherung_sicherbar(NULL, NULL, true), "NULL: nein");

    /* -- Schlüssel -- */
    const char *s1 = kern_sicherung_schluessel(a, e_neu(a, 3, ORT_INTERN, "/b", "/a"));
    const char *s2 = kern_sicherung_schluessel(a, e_neu(a, 3, ORT_INTERN, "/a", "/b"));
    pruefe(!strcmp(s1, s2) && !strcmp(s1, "3:/a|/b"), "Schlüssel unabhängig von der Reihenfolge");
    pruefe(strcmp(s1, kern_sicherung_schluessel(a, e_neu(a, 4, ORT_INTERN, "/a", "/b"))) != 0, "Schlüssel mit Bereich");

    /* -- inhalt.json hin und zurück -- */
    si_datei d1[2] = { dt("/user/home/1/savedata/CUSA1/sdimg_x", 1024, 'a', 1000), dt("/user/home/1/savedata/CUSA1/x.bin", 96, 'b', 1001) };
    si_datei d2[1] = { dt("/user/home/1/trophy/data/NPWR1_00/trophy.img", 2097152, 'c', 2000) };
    si_eintrag ee[2]; memset(ee, 0, sizeof ee);
    ee[0].schluessel = "2:/user/home/1/savedata/CUSA1"; ee[0].kat = 2; ee[0].block = "Heavy Rain"; ee[0].text = "Heavy Rain – Spielstände";
    ee[0].s[0] = (si_stand){ 1700, "e/0001/1700", d1, 2, "INSERT …" }; ee[0].sn = 1;
    ee[1].schluessel = "3:/user/home/1/trophy/data/NPWR1_00"; ee[1].kat = 3; ee[1].block = "Driveclub"; ee[1].text = "Fortschritt"; ee[1].ps4tr = "NPWR05254_00";
    ee[1].s[0] = (si_stand){ 1800, "e/0002/1800", d2, 1, NULL }; ee[1].sn = 1;
    si_inhalt in = { "1.9", "CFI-7121 PS5-671", "1a1a1a1a", "13.60", ee, 2 };
    const char *j = kern_sicherung_json(a, &in);
    si_inhalt aus; const char *g;
    pruefe(j && kern_sicherung_lesen(a, j, &aus, &g), "inhalt.json geschrieben und gelesen");
    pruefe(aus.n == 2 && !strcmp(aus.konto, "1a1a1a1a") && !strcmp(aus.firmware, "13.60") && !strcmp(aus.konsole, "CFI-7121 PS5-671"), "Kopf zurück");
    pruefe(aus.n == 2 && aus.e[0].kat == 2 && aus.e[0].sn == 1 && aus.e[0].s[0].dn == 2 && aus.e[0].s[0].d[0].groesse == 1024
           && !strcmp(aus.e[0].s[0].d[1].sha256, d1[1].sha256) && aus.e[0].s[0].d[0].modus == 0700 && !strcmp(aus.e[0].s[0].zeilen, "INSERT …"), "Eintrag 1 mit Dateien und Zeilen zurück");
    {   /* Prüfung 703 P1: Bereich 1 (Homebrew unter Spiele) muss lesbar sein - vorher verwarf ein einziger solcher Eintrag die ganze Liste */
        si_eintrag e1[1]; memset(e1, 0, sizeof e1);
        e1[0].schluessel = "1:/user/data/homebrew/PPSA58001"; e1[0].kat = 1; e1[0].block = "Lantern Miner"; e1[0].text = "Lantern Miner – Spieldatei";
        e1[0].s[0] = (si_stand){ 1900, "e/0003/1900", d2, 1, NULL }; e1[0].sn = 1;
        si_inhalt i1 = { "1.9", "CFI-7121 PS5-671", "1a1a1a1a", "13.60", e1, 1 };
        si_inhalt a1; const char *g1 = NULL;
        pruefe(kern_sicherung_lesen(a, kern_sicherung_json(a, &i1), &a1, &g1) && a1.n == 1 && a1.e[0].kat == 1, "Bereich 1 (Homebrew unter Spiele) wird gelesen (Prüfung 703 P1)");
    }
    pruefe(aus.n == 2 && aus.e[1].ps4tr && !strcmp(aus.e[1].ps4tr, "NPWR05254_00") && !strcmp(aus.e[1].block, "Driveclub") && aus.e[1].s[0].zeilen == NULL, "Eintrag 2 mit PS4-Trophäen zurück");
    pruefe(kern_sicherung_finde(&aus, "3:/user/home/1/trophy/data/NPWR1_00") == &aus.e[1] && !kern_sicherung_finde(&aus, "9:x"), "finden über den Schlüssel");

    {   /* E-2912-09: Konten mit Name und Account-ID in der Inhaltsliste */
        si_eintrag ek[3]; memset(ek, 0, sizeof ek); const char *sk[3] = { "2:/user/home/1a2b3c4d/savedata/CUSA1", "2:/user/home/2a2b3c4d/savedata/CUSA1", "2:/user/home/3a2b3c4d/savedata/CUSA1" };
        for (int i = 0; i < 3; i++) { ek[i].schluessel = sk[i]; ek[i].kat = 2; ek[i].block = "X"; ek[i].text = "X"; ek[i].s[0] = (si_stand){ 1700, "staende/1.tar", d1, 2, NULL }; ek[i].sn = 1; }
        si_inhalt ik = { "2.0", "PS5-0123456789ab", "", "14.42", ek, 3 }, zk; const char *gk = NULL;
        pruefe(!kern_sicherung_konten_merken(a, &ik) && ik.kn == 0 && !strstr(kern_sicherung_json(a, &ik), "konten"), "E-2912-09: ohne Benutzerdienst (PC) bleibt die Liste wie bisher");
        kern_konto_name = t_kname; kern_konto_kennung = t_kid;
        bool neu1 = kern_sicherung_konten_merken(a, &ik), neu2 = kern_sicherung_konten_merken(a, &ik);
        pruefe(neu1 && !neu2 && ik.kn == 2, a_fmt(a, "E-2912-09: zwei Konten dieser PS5 gemerkt, das dritte gibt es hier nicht (%d), zweites Mal nichts Neues", ik.kn));
        ik.modell = "CFI-7121"; const char *jk = kern_sicherung_json(a, &ik); bool gel = kern_sicherung_lesen(a, jk, &zk, &gk);
        const si_konto *k1 = gel ? kern_sicherung_konto_daten(&zk, "1a2b3c4d") : NULL, *k2 = gel ? kern_sicherung_konto_daten(&zk, "2a2b3c4d") : NULL;
        pruefe(k1 && k2 && !strcmp(k1->name, "Testname_A") && !strcmp(k1->id, "0123456789abcdef") && !strcmp(k2->name, "Testname B") && !k2->id && !kern_sicherung_konto_daten(&zk, "3a2b3c4d")
               && zk.modell && !strcmp(zk.modell, "CFI-7121"), "E-2912-09: Name, Account-ID und Modell hin und zurück; Konto ohne Account-ID ohne Angabe");
        kern_konto_name = NULL; kern_konto_kennung = NULL;
        si_inhalt b1 = zk; pruefe(!kern_sicherung_konten_merken(a, &b1) && b1.kn == 2, "E-2912-09: Konten einer anderen PS5 bleiben in der Liste stehen");
        const char *boese = "{\"format\":2,\"konten\":[{\"nr\":\"../../x\",\"name\":\"A\"},{\"nr\":\"1a2b3c4d\",\"name\":\"A\\nB\",\"account_id\":\"xyz\"},{\"nr\":\"1a2b3c4d\",\"name\":\"C\"},7],\"eintraege\":[]}";
        gel = kern_sicherung_lesen(a, boese, &zk, &gk);
        pruefe(gel && zk.kn == 1 && !zk.k[0].name && !zk.k[0].id, "E-2912-09: veränderte Liste - ungültige Nummer, Steuerzeichen, falsche ID und doppelte Konten werden nicht übernommen");
        const char *rp = kern_konto_fernspiel(a, "0123456789abcdef");
        pruefe(rp && !strcmp(rp, "782riWdFIwE=") && !kern_konto_fernspiel(a, "0000000000000000") && !kern_konto_fernspiel(a, "123"), a_fmt(a, "E-2912-09: Schreibweise für Remote Play (%s)", rp ? rp : "-"));
    }
    {   /* F-055 (Prüfung 785 P3-4): in welchem Teil des Archivs - Teile zu 4000 MiB, 0 Byte, genau bis zum Ende, ein Byte darüber */
        const long long T4 = 4000LL << 20; const char *d = NULL; long long ab = -1; arena *b = arena_neu();
        bool ok = kern_archiv_stelle(b, "/x/S.tar", 512, 100, &d, &ab) && !strcmp(d, "/x/S.tar.001") && ab == 512;
        ok = ok && kern_archiv_stelle(b, "/x/S.tar", T4 - 100, 100, &d, &ab) && !strcmp(d, "/x/S.tar.001") && ab == T4 - 100;
        ok = ok && kern_archiv_stelle(b, "/x/S.tar", T4, 1, &d, &ab) && !strcmp(d, "/x/S.tar.002") && ab == 0;
        ok = ok && kern_archiv_stelle(b, "/x/S.tar", 2 * T4 + 7, 9, &d, &ab) && !strcmp(d, "/x/S.tar.003") && ab == 7;
        ok = ok && !kern_archiv_stelle(b, "/x/S.tar", T4 - 100, 101, &d, &ab) && !kern_archiv_stelle(b, "/x/S.tar", 5, 0, &d, &ab) && !kern_archiv_stelle(b, "/x/S.tar", -1, 5, &d, &ab);
        pruefe(ok, "F-055: Stelle im Sicherungsarchiv (Teil und Versatz), über zwei Teile: keine"); arena_frei(b);
    }
    {   /* E-2912-09 (da_Chris86 21:42: nichts, was auf den Nutzer hinweist, in den Protokollen) */
        const char *nr[] = { "1a2b3c4d", "2a2b3c4d" }; kern_id_konten(nr, 2);
        kern_id_geheim("Testname_A", "[Kontoname]"); kern_id_geheim("0123456789abcdef", "[Account-ID]"); kern_id_geheim("782riWdFIwE=", "[Account-ID]");
        bool ok = ohne_gleich("   gesichert: Spielstand PPSA1 · 2:/user/home/1a2b3c4d/savedata/PPSA1|/user/home/2a2b3c4d/x · 8 Dateien", "   gesichert: Spielstand PPSA1 · 2:/user/home/[Konto 1]/savedata/PPSA1|/user/home/[Konto 2]/x · 8 Dateien");
        ok &= ohne_gleich("Konto 9f9f9f9f gibt es auf der Konsole nicht mehr – geprüft: /user/home/9f9f9f9f → Antwort 550", "Konto A gibt es auf der Konsole nicht mehr – geprüft: /user/home/[Konto A] → Antwort 550");
        ok &= ohne_gleich("account 1a2b3c4d, sonst 2a2b3c4d", "account 1, sonst [Konto 2]");
        ok &= ohne_gleich("Sichern nach /mnt/usb0/PS5-Cleanup-Sicherung/PS5-0123456789ab", "Sichern nach /mnt/usb0/PS5-Cleanup-Sicherung/PS5-[Kennung]");
        ok &= ohne_gleich("Testname_A und 0123456789abcdef (782riWdFIwE=)", "[Kontoname] und [Account-ID] ([Account-ID])");
        /* Prüfung 781 P3-3: Anführungszeichen und "…" daneben, und Spielstand-Ordner vor dem ersten Nachschauen */
        ok &= ohne_gleich("„PS5-0123456789ab“ in /user/home/1a2b3c4d…", "„PS5-[Kennung]“ in /user/home/[Konto 1]…");
        ok &= ohne_gleich("/system_data/savedata_prospero/8e8e8e8e/db/user/savedata.db", "/system_data/savedata_prospero/[Konto B]/db/user/savedata.db");
        ok &= ohne_gleich("/mnt/usb0/20261229/x und /data/deadbeef/y", "/mnt/usb0/20261229/x und /data/deadbeef/y");
        ok &= ohne_gleich("„Testname_A“, Testname_A… – Testname_A·x, aber Testname_Aä und äTestname_A", "„[Kontoname]“, [Kontoname]… – [Kontoname]·x, aber Testname_Aä und äTestname_A");
        ok &= !strcmp(kern_ohne_identitaet_a(a, "/user/home/2a2b3c4d/x"), "/user/home/[Konto 2]/x") && !strcmp(kern_ohne_identitaet_a(a, "x"), "x");
        ok &= ohne_gleich("Besitzer 439041101, tbl_info_0439041101 und 0707476557", "Besitzer [Konto 1], tbl_info_[Konto 1] und [Konto 2]");
        ok &= ohne_gleich("4390411012 Byte, x439041101, 439041101a und 1439041101", "4390411012 Byte, x439041101, 439041101a und 1439041101");
        pruefe(ok, "Protokoll ohne Kontonummer, Kontoname, Account-ID und Kennung der Konsole");
        /* F-079 (da_Chris86 31.12.2026): wann etwas aufgenommen wurde, steht nicht im Protokoll - weder im Namen der Aufnahme (jede Sprache) noch im Dateinamen */
        ok = ohne_gleich("  gelöscht   Aufnahmen von DRIVECLUB™ (CUSA00003) – Trophäen-Video vom 29.12.2026, 23:34, 0:30   (über Sonys Löschdienst)", "  gelöscht   Aufnahmen von DRIVECLUB™ (CUSA00003) – Trophäen-Video vom [Zeit], 0:30   (über Sonys Löschdienst)");
        ok &= ohne_gleich("Captures of X (PPSA1) – Screenshot from 2026-11-30 18:44", "Captures of X (PPSA1) – Screenshot from [Zeit]");
        ok &= ohne_gleich("Mediengalerie: /av_contents/photo/NPXS40087/PPSA38500/060/20261130_184448_00387497.jxr -> 0x00000000", "Mediengalerie: /av_contents/photo/NPXS40087/PPSA38500/060/[Zeit]_00387497.jxr -> 0x00000000");
        ok &= ohne_gleich("4:/user/av_contents/video/N/C/032/20261229_234133_00430769.mp4|/user/av_contents/video/N/C/032/20261229_234133_00430769.ext", "4:/user/av_contents/video/N/C/032/[Zeit]_00430769.mp4|/user/av_contents/video/N/C/032/[Zeit]_00430769.ext");
        ok &= ohne_gleich("/user/av_contents/photo/N/C/001/Mein Bild_20201121100918.jpg, 20201121_100918.png", "/user/av_contents/photo/N/C/001/Mein Bild_[Zeit].jpg, [Zeit].png");
        ok &= ohne_gleich("  gelöscht   Aufnahmen von X (PPSA1) – Screenshot (IMG_20261130_184448.jpg)", "  gelöscht   Aufnahmen von X (PPSA1) – Screenshot (IMG_[Zeit].jpg)");   /* Prüfung 795 P3-1 */
        ok &= ohne_gleich("Captures of X (PPSA1) – Video (a20261130184448.mp4), 0:30", "Captures of X (PPSA1) – Video (a[Zeit].mp4), 0:30");
        {   static const char *const V[4][2] = { { "Screenshot vom ", "Screenshot from " }, { "Video vom ", "Video from " }, { "Trophäen-Screenshot vom ", "Trophy screenshot from " }, { "Trophäen-Video vom ", "Trophy video from " } };
            for (int i = 0; i < 4; i++) { const char *f[SP_ALLE_MAX]; int n = sp_alle(V[i][0], V[i][1], f); ok &= n == SP_ANZAHL;
                for (int j = 0; j < n; j++) ok &= ohne_gleich(a_fmt(a, "X – %s2026-11-30 18:44 – Konto 1", f[j]), a_fmt(a, "X – %s[Zeit] – Konto 1", f[j])); } }
        pruefe(ok, "F-079: Protokoll ohne Datum und Uhrzeit der Aufnahmen, in jeder Sprache");
        const char *bleibt[] = { "gesichert am 30.12.2026, 18:02", "Protokoll: /mnt/usb0/ps5cleanup_log_2026-12-30_231117.txt", "/data/ps5upload/dbcopy/backup-dbr-20261230_134700/app.db", "20261399_184448_00387497 und 20261130_254448_00387497",
                                 "2026-12-30 23:11:17 Bau 2612302147 · 120261130184448 Byte", "Video 2026-11-30 18:44", "20261130",
                                 "  gelöscht   /data/x/crash_20261230231117.log", "/user/av_contents/photo/N/C/001/a.jpg /data/y/backup-dbr-20261230_134700", "Aufnahmen von 20261104175554 (PSCL00002)" };   /* Prüfung 795 P3-2 */
        ok = true; for (size_t i = 0; i < sizeof bleibt / sizeof *bleibt; i++) ok &= ohne_gleich(bleibt[i], bleibt[i]);
        pruefe(ok, "F-079: andere Zeiten und Nummern bleiben stehen");
        {   /* F-080 (da_Chris86 31.12.2026 11:59 "protokoll ist abgeschnitten"): passt es, bleibt alles; sonst wird erst die Fundliste kürzer, nie der Anfang */
            sliste z = {0}; sl_add(a, &z, "Fassung: 2.0 App"); for (int i = 0; i < 300; i++) sl_add(a, &z, a_fmt(a, "11:50:%02d Zeile %d – ä", i % 60, i));
            const char *log = sl_join(a, &z, "\n"); sliste f = {0}; sl_add(a, &f, "===== Funde (900) – Liste ====="); for (int i = 0; i < 900; i++) sl_add(a, &f, a_fmt(a, "  [ ] Eintrag %d · /user/data/ä%d", i, i));
            const char *alles = VERB(a, log, "\n\n", sl_join(a, &f, "\n"), "\n"); const size_t n = strlen(alles), nl_ = strlen(log);
            ok = h_protokoll_kuerzen(a, alles, n) == alles;
            const char *k1 = h_protokoll_kuerzen(a, alles, n - 1), *k2 = h_protokoll_kuerzen(a, alles, nl_ + 400), *k3 = h_protokoll_kuerzen(a, alles, nl_ / 2), *k4 = h_protokoll_kuerzen(a, log, 500);
            ok &= strlen(k1) <= n - 1 && !strncmp(k1, log, nl_) && strstr(k1, "Eintrag 890 ") && strstr(k1, "[gekürzt/shortened]");
            ok &= strlen(k2) <= nl_ + 400 && !strncmp(k2, log, nl_) && strstr(k2, "Eintrag 1 ") && !strstr(k2, "Eintrag 100 ");
            ok &= strlen(k3) <= nl_ / 2 && !strncmp(k3, log, nl_ / 8) && strstr(k3, "\n  … [gekürzt/shortened]\n11:") && strstr(k3, "Zeile 299 ") && !strstr(k3, "Eintrag");   /* NEU 2.1 (Prüfung 796 P3): Beginn und Ende des Ablaufs, gekürzt wird in der Mitte */
            /* NEU 2.1 (Prüfung 796 P3): passt der Ablauf knapp noch ganz, steht keine Zeile doppelt da */
            for (size_t m = nl_ - 200; m < nl_ + 400; m += 7) { const char *k = h_protokoll_kuerzen(a, alles, m), *e = strstr(k, "Fassung: 2.0 App"); ok &= strlen(k) <= m && e && !strstr(e + 1, "Fassung: 2.0 App"); const char *z5 = strstr(k, "Zeile 5 "); ok &= z5 && !strstr(z5 + 1, "Zeile 5 "); }
            ok &= strlen(k4) <= 500 && !strncmp(k4, "Fassung: 2.0 App\n", 17) && strstr(k4, "Zeile 299 ") && !strcmp(h_protokoll_kuerzen(a, alles, 10), "");
            for (size_t m = 60; m < n; m += 977) { const char *k = h_protokoll_kuerzen(a, alles, m); ok &= strlen(k) <= m; for (const unsigned char *q = (const unsigned char *)k; *q; q++) if (*q == 0xC3) ok &= (q[1] & 0xC0) == 0x80; }
            pruefe(ok, "F-080: Protokoll der Rückmeldung - Anfang bleibt, erst wird die Fundliste kürzer");
        }
        ok = ohne_gleich("PPSA01234 · 1a2b3c4d5e · Testname_AB · /user/home/1/x · PS5-Cleanup-Sicherung · Konto 1 · Konto 12345678x", "PPSA01234 · 1a2b3c4d5e · Testname_AB · /user/home/1/x · PS5-Cleanup-Sicherung · Konto 1 · Konto 12345678x");
        char *u = kern_ohne_identitaet("Nachschauen beginnt"); ok = ok && !u && !kern_ohne_identitaet("") && !kern_ohne_identitaet(NULL); free(u);
        pruefe(ok, "Protokoll: alles andere bleibt Zeichen für Zeichen");
    }

    /* -- kaputte oder veränderte Listen werden abgelehnt -- */
    pruefe(!kern_sicherung_lesen(a, "{\"format\":3,\"eintraege\":[]}", &aus, &g) && g && strstr(g, "neueren Version"), "neueres Format: abgelehnt, Meldung \"bitte aktualisieren\"");
    pruefe(aus.neuer_format, "neueres Format: als \"neuere Version\" erkannt (Prüfung 729 P2-2)");
    {   si_inhalt f1; const char *g1 = NULL;   /* Prüfung 729 P3-3: Format 1 (Dateien als Liste) bleibt lesbar */
        const char *j1 = "{\"format\":1,\"version\":\"1.9\",\"eintraege\":[{\"schluessel\":\"6:/data/beispiel\",\"bereich\":6,\"staende\":[{\"zeit\":1797971673,\"ablage\":\"staende/000001-1797971673.tar\",\"dateien\":["
            "{\"pfad\":\"/data/beispiel\",\"ordner\":true,\"modus\":511,\"uid\":0,\"gid\":0,\"zeit\":1797971600},"
            "{\"pfad\":\"/data/beispiel/a.txt\",\"modus\":438,\"uid\":0,\"gid\":0,\"zeit\":1797971600,\"groesse\":3,\"versatz\":1024,\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\"}]}]}]}";
        bool ok1 = kern_sicherung_lesen(a, j1, &f1, &g1) && f1.n == 1 && f1.e[0].sn == 1 && f1.e[0].s[0].dn == 2 && f1.e[0].s[0].d[0].ordner
                   && f1.e[0].s[0].d[1].groesse == 3 && f1.e[0].s[0].d[1].versatz == 1024 && !f1.neuer_format;
        pruefe(ok1, "Format 1 (ältere Inhaltsliste): wird gelesen");
    }
    {   /* FESTE REGEL (23.12.2026): die echte Sicherung aus 1.9 (Testkonsole, Format 2) muss jede Version lesen - nie ändern, nur ergänzen */
        FILE *fv = fopen(VORLAGE_19 "/inhalt.json", "rb"); char *t = NULL; size_t n = 0;
        if (fv) { fseek(fv, 0, SEEK_END); long l = ftell(fv); fseek(fv, 0, SEEK_SET); t = a_hole(a, (size_t)l + 1); n = fread(t, 1, (size_t)l, fv); t[n] = 0; fclose(fv); }
        si_inhalt v; const char *gv = NULL;
        bool ok = t && kern_sicherung_lesen(a, t, &v, &gv) && v.n == 6 && v.version && !strcmp(v.version, "1.9");
        int dat = 0; for (int i = 0; ok && i < v.n; i++) { ok = v.e[i].sn >= 1 && v.e[i].s[0].dn > 0 && v.e[i].s[0].ablage; for (int j = 0; ok && j < v.e[i].s[0].dn; j++) if (!v.e[i].s[0].d[j].ordner) dat++; }
        pruefe(ok && dat > 0, a_fmt(a, "Sicherung aus 1.9 (Vorlage): 6 Einträge, %d Dateien gelesen%s%s", dat, gv ? " - " : "", gv ? gv : ""));
        int kat[KAT_ANZ + 1] = { 0 }; for (int i = 0; ok && i < v.n; i++) kat[v.e[i].kat]++;
        pruefe(ok && kat[1] && kat[3] && kat[4] && kat[6], "Sicherung aus 1.9 (Vorlage): Spiele, Trophäen, Bilder & Videos, Apps");
    }
    {   /* NEU 1.9 (Prüfung 710 P2-3): Format 2 - ein Name, der mit ".." beginnt, ist erlaubt; ein Pfadteil ".." nicht */
        const char *sha = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
        const char *k1 = a_fmt(a, "{\"format\":2,\"eintraege\":[{\"schluessel\":\"2:/user/data/x\",\"bereich\":2,\"staende\":[{\"zeit\":1,\"ablage\":\"staende/1.tar\",\"dateien_z\":\"/user/data/..name\\tf\\t5\\t%s\\t512\\t420\\t0\\t0\\t7\\n\"}]}]}", sha);
        si_inhalt f2; const char *g2 = NULL;
        pruefe(kern_sicherung_lesen(a, k1, &f2, &g2) && f2.n == 1 && f2.e[0].s[0].dn == 1 && !strcmp(f2.e[0].s[0].d[0].pfad, "/user/data/..name")
               && f2.e[0].s[0].d[0].versatz == 512 && f2.e[0].s[0].d[0].groesse == 5, "Format 2: Name mit \"..\" am Anfang wird gelesen");
        const char *k2 = a_fmt(a, "{\"format\":2,\"eintraege\":[{\"schluessel\":\"2:/user/data/x\",\"bereich\":2,\"staende\":[{\"zeit\":1,\"ablage\":\"staende/1.tar\",\"dateien_z\":\"/user/data/../x\\tf\\t5\\t%s\\t512\\t420\\t0\\t0\\t7\\n\"}]}]}", sha);
        pruefe(!kern_sicherung_lesen(a, k2, &f2, &g2), "Format 2: Pfadteil \"..\" abgelehnt");
        const char *k3 = a_fmt(a, "{\"format\":2,\"eintraege\":[{\"schluessel\":\"2:/user/data/x\",\"bereich\":2,\"staende\":[{\"zeit\":1,\"ablage\":\"staende/1.tar\",\"dateien_z\":\"/user/data/x\\tf\\t5\\t%s\\t512\"}]}]}", sha);
        pruefe(!kern_sicherung_lesen(a, k3, &f2, &g2), "Format 2: fehlende Felder abgelehnt");
    }   /* 1.9: 1 und 2 werden gelesen */
    pruefe(!kern_sicherung_lesen(a, "kaputt", &aus, &g), "kein JSON: abgelehnt");
    pruefe(!kern_sicherung_lesen(a, NULL, &aus, &g), "NULL: abgelehnt");
    { char *t = a_kopie(a, j); char *p = strstr(t, "/user/home/1/savedata/CUSA1/x.bin"); memcpy(p, "/../home/1", 10); pruefe(!kern_sicherung_lesen(a, t, &aus, &g), "Pfad mit /.. : abgelehnt"); }
    { char *t = a_kopie(a, j); char *p = strstr(t, d1[1].sha256); p[3] = 'Z'; pruefe(!kern_sicherung_lesen(a, t, &aus, &g), "falsche Prüfsumme im Text: abgelehnt"); }
    { char *t = a_kopie(a, j); char *p = strstr(t, "\"e/0002/1800\""); memcpy(p + 1, "../02", 5); pruefe(!kern_sicherung_lesen(a, t, &aus, &g), "Ablage mit .. : abgelehnt"); }
    { char *t = a_kopie(a, j); char *p = strstr(t, "\"/user/home/1/trophy"); p[1] = 'u'; p[1] = 'x'; memmove(p + 1, p + 2, strlen(p + 2) + 1); pruefe(!kern_sicherung_lesen(a, t, &aus, &g), "Pfad ohne / am Anfang: abgelehnt"); }

    /* -- Abgleich -- */
    si_stand st = { 1700, "e/1", d1, 2, NULL };
    pruefe(kern_sicherung_zustand(&st, NULL, 0) == SI_FEHLT, "nichts da: fehlt");
    si_datei j1[2] = { d1[0], d1[1] };
    pruefe(kern_sicherung_zustand(&st, j1, 2) == SI_GLEICH, "gleich: nichts zu tun");
    si_datei j2[2] = { d1[0], dt("/user/home/1/savedata/CUSA1/x.bin", 96, 'e', 5000) };
    pruefe(kern_sicherung_zustand(&st, j2, 2) == SI_NEUER, "auf der Konsole jünger und anders: neuer");
    si_datei j3[2] = { d1[0], dt("/user/home/1/savedata/CUSA1/x.bin", 50, 'e', 900) };
    pruefe(kern_sicherung_zustand(&st, j3, 2) == SI_ANDERS, "anders, aber nicht jünger: anders");
    si_datei j4[1] = { d1[0] };
    pruefe(kern_sicherung_zustand(&st, j4, 1) == SI_ANDERS, "eine Datei fehlt: anders");
    si_datei j5[1]; memset(j5, 0, sizeof j5); j5[0].pfad = "/user/home/1/savedata/CUSA1"; j5[0].ordner = true; j5[0].zeit = 9999;
    pruefe(kern_sicherung_zustand(&st, j5, 1) == SI_FEHLT, "nur der leere Ordner übrig: fehlt");
    si_datei j6[3] = { d1[0], d1[1], dt("/user/home/1/savedata/CUSA1/neu.bin", 5, 'f', 9000) };
    pruefe(kern_sicherung_zustand(&st, j6, 3) == SI_NEUER, "neue Datei dazu: neuer");

    /* -- Stände: neuester + der davor -- */
    si_eintrag e; memset(&e, 0, sizeof e); si_stand w;
    si_stand a1 = { 1, "s1", NULL, 0, NULL }, a2 = { 2, "s2", NULL, 0, NULL }, a3 = { 3, "s3", NULL, 0, NULL };
    pruefe(kern_sicherung_stand_dazu(&e, &a1, &w) == NULL && e.sn == 1, "erster Stand");
    pruefe(kern_sicherung_stand_dazu(&e, &a2, &w) == NULL && e.sn == 2 && e.s[0].zeit == 2 && e.s[1].zeit == 1, "zweiter Stand, erster dahinter");
    const si_stand *weg = kern_sicherung_stand_dazu(&e, &a3, &w);
    pruefe(weg && !strcmp(weg->ablage, "s1") && e.sn == 2 && e.s[0].zeit == 3 && e.s[1].zeit == 2, "dritter Stand: ältester fällt weg");

    dateibefehle(a);

    arena_frei(a);
    printf("FEHLERZAHL %d\n", fehler);
    return fehler != 0;
}
