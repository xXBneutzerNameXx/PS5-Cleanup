/* PS5 Cleanup - ps5cleanup.elf: EINE ELF für den Payload-Lader
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * 1. Legt beim ersten Start die eigene Startbildschirm-Kachel "PS5 Cleanup" an (kachel.c).
 * 2. Startet die Vollbild-Oberfläche mit DualSense (start_hbldr.c) aus dem EIGENEN Startordner /system_ex/app/PSCL00002
 *    (startordner.h, legt ihn beim ersten Start an - Freigabe da_Chris86 29.10.2026 21:23). Kein Homebrew Launcher nötig.
 * 3. Bleibt im Hintergrund und wartet auf 127.0.0.1:9099. Ein Druck auf die Kachel öffnet diese Adresse im
 *    Browser der PS5 -> die Oberfläche wird erneut im Vollbild gestartet (der Browser wird dabei geschlossen).
 *    Läuft schon ein Hintergrundteil (Port belegt), startet dieser Aufruf nur die Oberfläche und endet.
 * 4. NEU 1.0.6: Läuft die Oberfläche schon (Prozess "ps5cleanup_ui"), wird sie NICHT neu gestartet - sonst
 *    würde ein laufendes Löschen abgebrochen. Es kommt nur eine Meldung.
 * Nach einem Neustart der PS5 muss ps5cleanup.elf wieder geladen werden (wie ShadowMountPlus).
 * Der Hintergrundteil löscht sonst nichts und liest keine Daten der PS5 - gelöscht wird in der Oberfläche nach Bestätigung.
 * 5. NEU 1.0.6 (da_Chris86 29.10.2026 23:08): Selbstentfernung - die Oberfläche übergibt nach der Bestätigung den Auftrag
 *    "/ps5cleanup-selbstweg". Der Hintergrundteil bestätigt, wartet nachweislich auf das Ende der Oberfläche und entfernt
 *    dann die eigene Kachel (Sony) und den eigenen Startordner (selbstweg.c), meldet das geprüfte Ergebnis und beendet sich.
 *    Wählt man am Ende "Neu starten", übernimmt er auch den Neustart - erst nach der Entfernung ("/ps5cleanup-neustart").
 *    da_Chris86 02.11.2026: kein "Ausschalten" mehr (gab es 30.10.-02.11.2026 nur für den Datenbank-Neuaufbau).
 * 6. NEU 1.3 (Hintergrundbetrieb, Plan S6; mit HG_ELF gebaut): Beim Laden startet nur der Hintergrund (Prozess "ps5cleanup_hg", ohne
 *    Bildschirm, mit Browser-Bedienung auf 9100) - er meldet selbst die Browser-Adresse. Die Kachel startet die TV-App (wie bisher die
 *    Oberfläche, im Startordner PSCL00002); läuft der Hintergrund nicht mehr, startet sie ihn vorher neu. Die Selbstentfernung wartet, bis
 *    Hintergrund UND TV-App beendet sind.
 */
#include <errno.h>
#include <pthread.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "start_hbldr.h"
#include "kachel.h"
#include "selbstweg.h"
#include "app_kachel.h"   /* NEU 1.4: die App mit eigener Kachel (PSCL00001) */
#include <sys/select.h>
#include <sys/syscall.h>   /* NEU 1.6: SYS_thr_set_name (eigener Prozessname) */
int sceSystemServiceRequestReboot(void);
int sceSystemServiceParamGetInt(int param_id, int *value);   /* NEU 1.1: Systemsprache (wie app/plattform_ps5.c plattform_englisch) */
int sceSystemServiceGetAppIdOfRunningBigApp(void);                   /* NEU 1.0.8 (3.2): Oberfläche sauber beenden */
int sceSystemServiceKillApp(int app_id, int how, int reason, int core_dump);
int sceKernelGetAppState(int app_id, int *a, int *b);
int sceKernelGetAppInfo(int pid, void *info);                       /* NEU 1.0.8 (Codex-Prüfung 75): zu welcher App gehört ein Prozess */
#ifndef SO_ID
#define SO_ID "PSCL00002"
#endif
#define SO_DIR_TEXT "/system_ex/app/" SO_ID   /* NEU 1.4: Kennung kommt aus dem Bau (Testfassung probe: PSCL00001) */
/* NEU 1.8 (Kernel-Panik, PS5-Tests 13.12.2026): mit eingebetteter App und Hintergrund ist die Oberfläche das App-Programm im eigenen
 * Startordner, normal gestartet - ohne Debugger (startordner.h). Die klassische Oberfläche (UI_ELF) wird dann nicht mehr eingebettet. */
#if defined(HG_ELF) && defined(APP_EBOOT) && !defined(KACHEL_PROBE)
#ifndef SO_MIT_APP
#define SO_MIT_APP 1
#endif
#endif
#ifdef KACHEL_PROBE
#include "probe.h"
static int probe_start_fehler;
#endif

#define EINBINDEN(name, datei)                                              \
  __asm__(".section .rodata\n.global " #name "\n.balign 16\n" #name ":\n"   \
          ".incbin \"" datei "\"\n.global " #name "_ende\n" #name "_ende:\n" \
          ".byte 0\n.previous\n");                                          \
  extern const unsigned char name[], name##_ende[];
#ifndef SO_MIT_APP
EINBINDEN(oberflaeche_elf, UI_ELF)
#endif
EINBINDEN(kachel_icon, ICON_PNG)
#ifdef HG_ELF
EINBINDEN(hintergrund_elf, HG_ELF)   /* NEU 1.3: der Hintergrund (app.c, Fassung HINTERGRUND) */
#include "elfldr.h"
#include "../app/version_vgl.h"   /* NEU 1.5 (Arbeitsplan Punkt 7) */
#include "gepackt.h"
/* NEU 2.0 (29.12.2026): App und Hintergrund sind gepackt - ihre Marken stünden nicht mehr lesbar in dieser Datei. An ihnen erkennt jede Fassung seit 1.3
 * die ELF ("Update holen", die ELF in der App, "nie eine ältere ELF schicken"): Kennung (kern/kern_selbstschutz.c), Version (app/version_vgl.h) und Bau
 * (app/app.c) stehen deshalb hier noch einmal. Der Bau prüft, dass alle drei in der fertigen Datei stehen und zum Hintergrund passen (bauen_release.sh) */
__attribute__((used, retain)) static const char ELF_MARKEN[] = "PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz\0" VERSION_MARKE_KOPF APP_VERSION "\n\0" "PS5CLEANUP-BAU " HG_BAU "\n";
/* NEU 1.4-2.0 (26.11.2026, da_Chris86: "die App soll genauso wie die 11 funktionieren"): die Rechte der laufenden App-Oberflaeche nur
 * soweit anheben, dass Sony ihr dasselbe erlaubt wie der 11 (Bilder/Videos loeschen, sceContentDeleteByPath): System-Berechtigung
 * (authid), volle Faehigkeiten (caps) und uid 0 - aber NICHT das Wurzelverzeichnis/den Jail wechseln. Der Wechsel des Wurzelverzeichnisses
 * (elfldr_raise_privileges) nimmt der nativen App den Zugriff auf ihre eigenen Dateien und laesst sie abstuerzen (PS5-Test 26.11.2026 12:50).
 * Die authid/caps-Technik ist dieselbe, die die 11 schon fuer /dev/ddd nutzt (app/plattform_ps5.c rechte_anheben) - nur hier fuer einen
 * anderen Prozess (die App) statt den eigenen. 0 = angehoben. */
static int app_rechte_anheben(pid_t pid)
{
  static const unsigned char caps[16] = { 0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff };
  if (kernel_set_ucred_authid(pid, 0x4800000000000010ULL)) return -1;
  if (kernel_set_ucred_caps(pid, caps)) return -2;
  if (kernel_set_ucred_uid(pid, 0)) return -3;
  return 0;
}
#endif

#ifndef START_CWD
#define START_CWD "/data/homebrew/PS5Cleanup"
#endif

int sceUserServiceInitialize(void *);
int sceUserServiceTerminate(void);
/* Benachrichtigung oben rechts (Aufbau wie ShadowMountPlus include/sm_platform.h, GPL-3.0) */
typedef struct { char unused[45]; char message[3075]; } meldung_t;
int sceKernelSendNotificationRequest(int, meldung_t *, size_t, int);
static void melde(const char *t)
{
    meldung_t m; memset(&m, 0, sizeof m);
    snprintf(m.message, sizeof m.message, "%s", t);
    sceKernelSendNotificationRequest(0, &m, sizeof m, 0);
    klog_printf("PS5 Cleanup: %s\n", t);
}

#define UI_NAME "ps5cleanup_ui"     /* Prozessname der Oberfläche (max. 15 Zeichen) */

/* NEU 1.0.8 (Codex-Prüfung 75): App-Kennung eines Prozesses (sceKernelGetAppInfo, die Kennung steht vorne; großzügiger Puffer, falls der
 * Aufbau länger ist). -1 = unbekannt - dann wird nichts beendet. */
/* NEU 1.6 (Fundament, da_Chris86 06.12.2026: "Es muss nachweisbar sein."): was dieser Start an der Konsole verändert hat - die
 * Oberfläche holt es über 127.0.0.1 ab ("/ps5cleanup-startbericht") und schreibt es in ihr Protokoll. Nur im Speicher. */
static char startbericht[3072];
static size_t startbericht_n;
extern int start_hbldr_beendet;
static pthread_mutex_t sb_m = PTHREAD_MUTEX_INITIALIZER;   /* Codex 611 (P2): Kachel-Faden, Hauptfaden und Hintergrund-Schleife */
static void sb_add_frei(const char *t)   /* nur unter sb_m */
{
    if (!t || !t[0]) return;
    int r = snprintf(startbericht + startbericht_n, sizeof startbericht - startbericht_n, "%s\n", t);
    if (r > 0 && startbericht_n + (size_t)r < sizeof startbericht) startbericht_n += (size_t)r;
}
static void sb_add(const char *t) { pthread_mutex_lock(&sb_m); sb_add_frei(t); pthread_mutex_unlock(&sb_m); }
static int app_von_prozess(int pid)
{
    uint64_t info[64]; memset(info, 0, sizeof info);
    if (sceKernelGetAppInfo(pid, info) != 0) return -1;
    uint32_t id; memcpy(&id, info, sizeof id);
    return id ? (int)id : -1;
}

/* NEU 1.8: läuft die Oberfläche? >0 Prozess, -1 nein, -2 nicht feststellbar. Mit SO_MIT_APP über die Titel-Nummer des Startordners. */
static pid_t ui_prozess(void)
{
#ifdef SO_MIT_APP
    return (pid_t)app_prozess_von(SO_ID);
#else
    return start_hbldr_find_pid(UI_NAME);   /* Prüfung 672 P2-1: nicht sich selbst aufrufen */
#endif
}
/* NEU 2.0 (27.12.2026, da_Chris86 14:01/15:40): ab FW 14.00 zeigt die ELF ihr eigenes Bild wie bisher. Zwei Wege, nicht verwechseln:
 * - der alte Weg (start_hbldr_launch, bis 1.7, heute nur die Testfassung ohne Hintergrundteil) tauscht das Programm einer Systemkachel per
 *   Debugger; der stürzt ab 14.00 sofort ab ("[rtld] sys_dynlib_process_needed_and_relocate: this operation is not supported");
 * - der heutige Weg (SO_MIT_APP, seit 1.8, start_normal) startet unser signiertes App-Programm im Startordner PSCL00002 wie jede App.
 *   Geprüft am 27.12.2026 15:17 auf der .43 (14.23, kstuff): Start 0xC018, Bild da, keine rtld-Meldung.
 * Die Sperre vom 25.12. (Punkt 9 i, B16) galt fälschlich für beide. Nötig ist ab 14.00 nur kstuff (signiertes Programm) - ohne kstuff kein
 * Startversuch, sondern ein klarer Hinweis und die Bedienung im Browser. ShadowMount+ braucht dieser Weg nicht. */
static int ab_14(void) { return kachel_firmware() >= 1400; }
#ifdef SO_MIT_APP
static int ohne_vollbild(void) { return ab_14() && app_kstuff_alter() < 0; }
#else
/* alter Startweg ohne Hintergrundteil (Testfassung): dort IST die Oberfläche PS5 Cleanup - ohne sie liefe gar nichts.
 * NEU 2.0 (B16, Absturz .24 FW 14.42 am 25.12.2026 23:55:46): ein zweiter Start kurz danach ging einer Kernel-Panik voraus. Dort also ab
 * 14.00 nie Startordner und nie Start - die Testfassung meldet nur, dass sie auf dieser Firmware nicht läuft. */
static int ohne_vollbild(void) { return ab_14(); }
#endif
__attribute__((unused)) static void ohne_vollbild_melden(void)   /* ab 14.00 ohne kstuff: was fehlt und wie es bis dahin geht */
{
    char t[600];
    snprintf(t, sizeof t, SWT("PS5 Cleanup läuft im Hintergrund. Auf Firmware %u.%02u braucht das Bild am Fernseher kstuff: bitte kstuff laden, danach PS5 Cleanup noch einmal laden. Bis dahin geht es im Browser (Port 9100).",
                              "PS5 Cleanup is running in the background. On firmware %u.%02u the picture on the TV needs kstuff: please load kstuff, then load PS5 Cleanup again. Until then you can use the browser (port 9100)."),
             kachel_firmware() / 100, kachel_firmware() % 100);
    klog_printf("PS5 Cleanup: FW %u ohne kstuff - keine Oberfläche am Fernseher, nur Browser-Bedienung\n", kachel_firmware());
    melde(t);   /* kein sb_add: das Protokoll nennt es sonst "Beim Start verändert" - es ändert nichts */
}
#ifdef SO_MIT_APP
static int hintergrund_starten(int still);
static int port_offen(int port);
static int kstuff_rest(int *alter);
/* NEU 1.8: erst der Hintergrund (die Oberfläche zeigt und bedient ihn, wie die App), dann die Oberfläche als normale App. Läuft sie schon,
 * wird sie nur wieder nach vorne geholt - statt des alten Hinweises "über die PS-Taste zurück" (der in die Irre führte). */
static int oberflaeche_starten(void)
{
    static int erster = 1;
    pid_t laeuft = ui_prozess();
    /* Prüfung 672 P2-2: beim Laden dieser ELF (z. B. "Neue Version starten" aus einer älteren Oberfläche, die sich gerade beendet) bis zu 8 s
     * warten, bis sie weg ist - wie bis 1.7; danach wird ihr Startordner erneuert. Läuft sie dann noch, wird sie nur nach vorne geholt. */
    for (int w = 0; erster && w < 27 && laeuft > 0; w++) { usleep(300000); laeuft = ui_prozess(); }
    if (laeuft == -2) {
        melde(SWT("PS5 Cleanup: Es ließ sich nicht prüfen, ob PS5 Cleanup schon läuft - bitte über die PS-Taste nachsehen.", "PS5 Cleanup: could not check whether PS5 Cleanup is already running - please check via the PS button."));
        return -1;
    }
    /* Prüfung 672 P2-3: nur beim Laden dieser ELF einen laufenden Hintergrund nach seiner Fassung fragen (und ggf. ablösen); bei jedem weiteren
     * Kachel-Druck nur starten, wenn er fehlt - nie den eigenen, laufenden Hintergrund beenden */
    if (erster || start_hbldr_find_pid("ps5cleanup_hg") <= 0) { if (hintergrund_starten(1) < 0) { erster = 0; return -1; } }
    erster = 0;
    for (int w = 0; w < 20; w++) {   /* bis zu 5 s, bis der Hintergrund antwortet - sonst zeigt die Oberfläche kurz "nicht gestartet" */
        int da = 0;
        for (int pt = 9100; pt <= 9109 && !da; pt++) da = port_offen(pt);
        if (da) break;
        usleep(250000);
    }
    if (laeuft <= 0 && ohne_vollbild()) { ohne_vollbild_melden(); return 0; }   /* NEU 2.0: ab 14.00 ohne kstuff - Hintergrund läuft, Oberfläche nur im Browser */
    if (laeuft <= 0) {   /* nur wenn sie nicht läuft: ihre Dateien im Startordner prüfen bzw. erneuern */
        char text[400]; int umgehaengt = 0;
        int r = start_startordner(text, sizeof text, &umgehaengt);
        klog_printf("PS5 Cleanup: Startordner %s -> %d (umgehängt %d) %s\n", SO_DIR_TEXT, r, umgehaengt, text);
        if (r) { char t[480]; snprintf(t, sizeof t, "PS5 Cleanup: %s", text[0] ? text : SWT("Startordner nicht bereit - Start nicht möglich.", "Start folder not ready - cannot start.")); melde(t); return -1; }
    }
    /* F-021 (Prüfung 757 B3, 758): kstuff kann auch nach dieser ELF geladen worden sein - nie eine App öffnen oder nach vorne holen, solange es sich einrichtet */
    for (int kr, gemeldet = 0; (kr = kstuff_rest(NULL)) > 0; ) {
        klog_printf("PS5 Cleanup: kstuff ist noch jung - Oberfläche erst in %d s öffnen\n", kr);
        if (!gemeldet++) { char t[240]; snprintf(t, sizeof t, SWT("PS5 Cleanup: kstuff wurde gerade gestartet - PS5 Cleanup wartet noch %d s, bis es fertig ist.",
                                                                "PS5 Cleanup: kstuff has just been started - PS5 Cleanup waits %d s until it has finished."), kr); melde(t); }
        sleep((unsigned)kr);
    }
    int e = start_normal(laeuft > 0);   /* Sony liefert bei Erfolg die Kennung der App (z. B. 0x2018), Fehler sind negativ (PS5-Test 13.12.2026 11:40) */
    if (e < 0 && laeuft <= 0) {   /* NEU 1.9 (Prüfung 719, peppi01 0x80020008): läuft die Oberfläche trotzdem? sonst einmal wiederholen */
        klog_printf("PS5 Cleanup: Start der Oberfläche -> 0x%08X - prüfe, ob sie trotzdem läuft\n", (unsigned)e);
        pid_t up = ui_prozess();
        for (int w = 0; w < 10 && up == -1; w++) { usleep(300000); up = ui_prozess(); }
        if (up > 0) { klog_printf("PS5 Cleanup: Oberfläche läuft trotz 0x%08X\n", (unsigned)e); e = 0; }
        else if (up != -1) klog_printf("PS5 Cleanup: unklar, ob die Oberfläche läuft (%d) - kein zweiter Versuch\n", (int)up);   /* Prüfung 720 P3 */
        else { sleep(2); int e2 = start_normal(0); klog_printf("PS5 Cleanup: zweiter Startversuch -> 0x%08X\n", (unsigned)e2); if (e2 >= 0) e = e2; }
    }
    if (e < 0) {
        char t[600];
        if (laeuft > 0) snprintf(t, sizeof t, SWT("PS5 Cleanup läuft schon, ließ sich aber nicht nach vorne holen (0x%08X) - bitte über die PS-Taste zu PS5 Cleanup wechseln.",
                                                  "PS5 Cleanup is already running but could not be brought to the front (0x%08X) - please switch to PS5 Cleanup via the PS button."), (unsigned)e);
        else snprintf(t, sizeof t, SWT("PS5 Cleanup: Start fehlgeschlagen (0x%08X) - die Kachel PS5 Cleanup noch einmal drücken oder PS5 Cleanup im Browser bedienen (Port 9100).",
                                       "PS5 Cleanup: start failed (0x%08X) - press the PS5 Cleanup tile again or use PS5 Cleanup in the browser (port 9100)."), (unsigned)e);
        melde(t); sb_add(strncmp(t, "PS5 Cleanup: ", 13) ? t : t + 13);   /* NEU 1.9 (Prüfung 719): der Code auch ins Protokoll (Startbericht) */
        return -1;
    }
    if (laeuft > 0) klog_printf("PS5 Cleanup: Oberfläche (Prozess %d) nach vorne geholt\n", (int)laeuft);
    else klog_printf("PS5 Cleanup: Oberfläche als normale App gestartet (%s)\n", SO_ID);
    return 0;
}
#else
static int oberflaeche_starten(void)
{
    if (ohne_vollbild()) {   /* NEU 2.0 (B16): ab FW 14.00 nie die Systemkachel dieser Testfassung starten (Absturz .24 25.12.2026) */
        klog_printf("PS5 Cleanup: FW %u - Testfassung ohne App-Betrieb: kein Start der Oberfläche (B16)\n", kachel_firmware());
        melde(SWT("PS5 Cleanup: Diese Testfassung läuft ab Firmware 14.00 nicht - bitte die normale Fassung über die App verwenden.",
                  "PS5 Cleanup: this test version does not run on firmware 14.00 or later - please use the normal version through the app."));
        return -1;
    }
    pid_t laeuft = ui_prozess();
    /* NEU 1.6 (Update "Neue Version starten"): die alte Oberfläche hat diese ELF gerade selbst an den ELF-Loader gegeben und beendet sich
     * im selben Moment - bis zu 8 s warten, bis sie weg ist, statt "läuft schon" zu melden */
    for (int w = 0; w < 27 && laeuft > 0; w++) { usleep(300000); laeuft = ui_prozess(); }
    if (laeuft > 0) {
        melde(SWT("PS5 Cleanup läuft schon - über die PS-Taste zurück zu PS5 Cleanup wechseln.", "PS5 Cleanup is already running - press the PS button to switch back to PS5 Cleanup."));
        return 0;
    }
    if (laeuft == -2) {   /* Codex-Prüfung 26: unklar, ob die Oberfläche läuft - lieber nicht neu starten (könnte ein Löschen abbrechen) */
        melde(SWT("PS5 Cleanup: Es ließ sich nicht prüfen, ob PS5 Cleanup schon läuft - bitte über die PS-Taste nachsehen.", "PS5 Cleanup: could not check whether PS5 Cleanup is already running - please check via the PS button."));
        return -1;
    }
    size_t n = (size_t)(oberflaeche_elf_ende - oberflaeche_elf);
    uint8_t *elf = malloc(n);
    if (!elf) { melde(SWT("PS5 Cleanup: zu wenig Speicher.", "PS5 Cleanup: not enough memory.")); return -1; }
    memcpy(elf, oberflaeche_elf, n);
    char *argv[] = { UI_NAME, NULL };
    char *envp[] = { NULL };
    pid_t pid = start_hbldr_launch(START_CWD, UI_NAME, elf, -1, argv, envp);
    free(elf);
    if (pid < 0) melde(SWT("PS5 Cleanup: Vollbild-Start fehlgeschlagen.", "PS5 Cleanup: full-screen start failed."));
    else klog_printf("PS5 Cleanup: Oberfläche gestartet (Prozess %d)\n", (int)pid);
#ifdef KACHEL_PROBE
    if (pid < 0) { probe_start_fehler = 1; probe_zeile("ERGEBNIS Start: die Oberfläche ließ sich unter %s NICHT starten", SO_ID); }
    else { usleep(1500000); char t[160]; probe_kennung(pid, t, sizeof t); probe_zeile("ERGEBNIS Start: Oberfläche läuft als Prozess %d - %s (laufende App 0x%x)", (int)pid, t, sceSystemServiceGetAppIdOfRunningBigApp()); }
#endif
    return pid < 0 ? -1 : 0;
}
#endif

#ifdef HG_ELF
static pid_t hg_kind = 0;   /* NEU 1.4 (PS5-Test 23.11.2026): von uns gestarteter Hintergrund - nach seinem Ende abholen (sonst bleibt er als
                             * Zombie in der Prozessliste und die Selbstentfernung wartet ewig auf "Oberfläche läuft noch") */
#define HG_NAME "ps5cleanup_hg"     /* NEU 1.3: Prozessname des Hintergrunds (max. 15 Zeichen) */
static int port_offen(int port)    /* antwortet etwas auf 127.0.0.1:port? */
{
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return 0;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int ja = !connect(c, (struct sockaddr *)&a, sizeof a);
    close(c);
    return ja;
}
#ifndef HG_BAU
#define HG_BAU ""
#endif
#ifndef APP_VERSION
#define APP_VERSION "0"
#endif
/* NEU 1.5 (PS5-Test 02.12.2026: eine neu geladene ELF ließ den schon laufenden älteren Hintergrund weiterlaufen - die Liste kam vom alten
 * Stand): kurze Anfrage an die Browser-Bedienung des laufenden Hintergrunds (nur 127.0.0.1). Antwort in aus (abgeschnitten), Länge oder -1. */
static int hg_http(int port, const char *anfrage, char *aus, size_t an)
{
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return -1;
    struct timeval tv = { 3, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(c, (struct sockaddr *)&a, sizeof a)) { close(c); return -1; }
    size_t l = strlen(anfrage), w = 0;
    while (w < l) { ssize_t k = send(c, anfrage + w, l - w, 0); if (k <= 0) { close(c); return -1; } w += (size_t)k; }
    size_t n = 0;
    while (n + 1 < an) { ssize_t k = recv(c, aus + n, an - 1 - n, 0); if (k <= 0) break; n += (size_t)k; }
    aus[n] = 0; close(c);
    return (int)n;
}
/* Wert hinter "<feld>":" in einer JSON-Antwort (nur einfache Texte ohne Anführungszeichen), "" = nicht da */
static void hg_feld(const char *t, const char *feld, char *aus, size_t an)
{
    char k[40]; snprintf(k, sizeof k, "\"%s\":\"", feld);
    const char *p = strstr(t, k); if (an) aus[0] = 0; if (!p) return;
    p += strlen(k); size_t o = 0;
    while (*p && *p != '"' && o + 1 < an) aus[o++] = *p++;
    aus[o] = 0;
}
/* 1 = der laufende Hintergrund ist dieselbe Fassung oder neuer (bleibt), 0 = er war älter/ein anderer Bau und hat sich beendet
 * (diese ELF startet ihren eigenen), -1 = er ist älter, beendet sich aber nicht (er arbeitet gerade) oder antwortet nicht verwertbar */
static int hg_abloesen(int port, pid_t p)
{
    static char b[1 << 20]; char k[80] = "", vnr[32] = "", bau[40] = "";   /* Prüfung 672 P2-3: ganze /zustand-Antwort (vnr/bau stehen am Ende) */
    if (hg_http(port, "GET / HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n", b, sizeof b) <= 0) return -1;
    const char *m = strstr(b, "name=\"k\" content=\"");
    if (!m) return -1;
    m += strlen("name=\"k\" content=\"");   /* Codex-Prüfung 591 (P2): 18 Zeichen, nicht 19 */ { size_t o = 0; while (*m && *m != '"' && o + 1 < sizeof k) k[o++] = *m++; k[o] = 0; }
    char q[256]; snprintf(q, sizeof q, "GET /zustand?v=0&k=%s HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n", k);
    if (!k[0] || hg_http(port, q, b, sizeof b) <= 0) return -1;
    hg_feld(b, "vnr", vnr, sizeof vnr); hg_feld(b, "bau", bau, sizeof bau);
    if (!vnr[0]) { klog_printf("PS5 Cleanup: Fassung des laufenden Hintergrunds nicht lesbar - er bleibt\n"); return 1; }   /* Prüfung 672 P2-3 */
    int vg = version_vgl(APP_VERSION, vnr[0] ? vnr : "0");
    klog_printf("PS5 Cleanup: laufender Hintergrund %s (Bau %s), diese ELF %s (Bau %s)\n", vnr[0] ? vnr : "?", bau[0] ? bau : "?", APP_VERSION, HG_BAU);
    if (vg < 0 || (vg == 0 && bau[0] && !strcmp(bau, HG_BAU))) return 1;   /* neuer oder genau dieser Bau: bleibt */
    static const char J[] = "{\"b\":\"beenden\"}";
    snprintf(q, sizeof q, "POST /befehl?k=%s HTTP/1.0\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: %d\r\n\r\n%s", k, (int)(sizeof J - 1), J);
    (void)hg_http(port, q, b, sizeof b);   /* der Hintergrund beendet sich nur, wenn er gerade nichts tut (nie mitten im Löschen) */
    for (int i = 0; i < 30; i++) { usleep(500000); if (start_hbldr_find_pid(HG_NAME) != p) { klog_printf("PS5 Cleanup: älterer Hintergrund beendet\n"); return 0; } }
    return -1;
}
/* NEU 1.3 (Plan S6): den Hintergrund starten, wenn er nicht schon läuft. still = keine Meldung, wenn er schon läuft (Kachel). */
static int hintergrund_starten(int still)
{
    pid_t p = start_hbldr_find_pid(HG_NAME);
    if (p > 0) {   /* NEU 1.4 (23.11.2026): läuft er, antwortet aber auf keinem Port der Browser-Bedienung (9100-9109), hängt er -
                     * Codex-Prüfung 529/530: er wird NICHT beendet (er könnte gerade löschen), nur gemeldet. Nach dem Ruhemodus öffnet ein
                     * Hintergrund ab 1.4 seine Verbindung selbst neu (app/fern.c). */
        int antwort = 0;
        for (int i = 0; i < 20 && !antwort; i++) {
            for (int pt = 9100; pt <= 9109 && !antwort; pt++) antwort = port_offen(pt);
            if (!antwort) { usleep(500000); p = start_hbldr_find_pid(HG_NAME); if (p <= 0) break; }   /* NEU 1.6 (Codex 613): er beendet sich gerade (Update) */
        }
        if (p > 0 && !antwort) {
            klog_printf("PS5 Cleanup: Hintergrund (Prozess %d) antwortet auf keinem Port 9100-9109\n", (int)p);
            melde(SWT("PS5 Cleanup läuft im Hintergrund, antwortet aber nicht. Bitte die PS5 neu starten und danach nur Jailbreak und PS5 Cleanup laden.",
                      "PS5 Cleanup is running in the background but does not respond. Please restart the PS5, then load only the jailbreak and PS5 Cleanup."));
            return -1;
        }
    }
    if (p > 0) {   /* NEU 1.5: ist er älter (oder ein anderer Bau derselben Version), beendet er sich, und diese ELF startet ihren */
        int pt = 0; for (int x = 9100; x <= 9109 && !pt; x++) if (port_offen(x)) pt = x;
        int r = pt ? hg_abloesen(pt, p) : 1;
        if (r < 0) {
            melde(SWT("PS5 Cleanup: Eine ältere Fassung läuft noch im Hintergrund und arbeitet gerade - bitte warten, bis sie fertig ist, und diese ELF dann noch einmal laden.",
                      "PS5 Cleanup: an older version is still running in the background and is busy - please wait until it has finished, then load this ELF again."));
            return -1;
        }
        if (r > 0) {
            if (!still) melde(SWT("PS5 Cleanup läuft schon im Hintergrund - die Kachel öffnet die App, im Browser geht es über Port 9100.", "PS5 Cleanup is already running in the background - the tile opens the app, in a browser use port 9100."));
            return 1;
        }
        p = start_hbldr_find_pid(HG_NAME);   /* r == 0: er ist weg - weiter wie beim ersten Start */
    }
    /* NEU 1.6 (Codex 613, Update "Neue Version starten"): hat sich der alte Hintergrund gerade beendet, gibt das System seinen Port 9100
     * erst einen Moment später frei - bis 5 s warten statt "Port belegt" */
    for (int w = 0; w < 10 && p == -1 && port_offen(9100); w++) { usleep(500000); p = start_hbldr_find_pid(HG_NAME); }
    if (p == -2) { melde(SWT("PS5 Cleanup: Es ließ sich nicht prüfen, ob PS5 Cleanup schon im Hintergrund läuft - nichts gestartet.", "PS5 Cleanup: could not check whether PS5 Cleanup is already running in the background - nothing started.")); return -1; }
    if (port_offen(9100)) {   /* z. B. die Oberfläche einer älteren Fassung (bis 1.2 lief die Browser-Bedienung in ihr) */
        melde(SWT("PS5 Cleanup: Port 9100 ist schon belegt - läuft noch eine ältere Fassung? Bitte die PS5 neu starten und nur diese ELF laden.", "PS5 Cleanup: port 9100 is already in use - is an older version still running? Please restart the PS5 and load only this ELF."));
        return -1;
    }
    int gp = 0; uint8_t *elf = gp_auspacken(hintergrund_elf, (size_t)(hintergrund_elf_ende - hintergrund_elf), NULL, &gp);   /* NEU 2.0: gepackt */
    if (!elf) {
        klog_printf("PS5 Cleanup: Hintergrund ließ sich nicht auspacken (%d)\n", gp);
        melde(gp == 1 ? SWT("PS5 Cleanup: zu wenig Speicher.", "PS5 Cleanup: not enough memory.")
                      : SWT("PS5 Cleanup: Diese Datei ist beschädigt - bitte PS5 Cleanup noch einmal herunterladen.", "PS5 Cleanup: this file is damaged - please download PS5 Cleanup again."));
        return -1;
    }
    char *argv[] = { HG_NAME, NULL };
    char *envp[] = { NULL };
    pid_t pid = elfldr_spawn(START_CWD, -1, elf, argv, envp);
    free(elf);
    if (pid < 0) melde(SWT("PS5 Cleanup: Der Hintergrund ließ sich nicht starten.", "PS5 Cleanup: the background part could not be started."));
    else { klog_printf("PS5 Cleanup: Hintergrund gestartet (Prozess %d)\n", (int)pid); hg_kind = pid; }
    return pid < 0 ? -1 : 0;
}
#endif
/* Läuft noch ein Teil von PS5 Cleanup, der vor der Selbstentfernung beendet sein muss? >0 Prozess, -1 keiner, -2 nicht feststellbar.
 * NEU 1.3: Oberfläche (TV-App) und Hintergrund. */
static int app_lief __attribute__((unused)) = 0;    /* NEU 1.4-2.0: die App lief beim Start schon (sie hat diese ELF selbst geschickt) */
static int app_modus = 0;   /* NEU 1.4: 1 = die App (PSCL00001) ist die Oberfläche, die ELF startet nur den Hintergrund */
static pid_t laeuft_noch(void)
{
    pid_t a = ui_prozess();
#ifdef HG_ELF
    pid_t b = start_hbldr_find_pid(HG_NAME);
    pid_t c = app_prozess();   /* NEU 1.4: die App mit eigener Kachel */
    if (b > 0) return b;
    if (a > 0) return a;
    if (c > 0) return c;
    return (a == -2 || b == -2 || c == -2) ? -2 : -1;
#else
    return a;
#endif
}
#ifdef HG_ELF
/* 1.7: "Als App installieren" (eigener Faden, Auftrag /ps5cleanup-app-installieren) entfernt - die ELF installiert keine App
 * (Entscheidung da_Chris86 23./24.11.2026); die Oberfläche fragt weiter den Stand über /ps5cleanup-app-status ab */
static int app_erneuern_spaeter;   /* NEU 1.6: App-Dateien erst erneuern, wenn die App geschlossen ist */
static char app_erneuern_von[32];
static volatile int app_wechsel = 0;   /* Übergabe an die App: 2 = App da, 3 = wartet auf ShadowMount (1 = "eben installiert" gibt es seit 1.7 nicht mehr) */
#endif
#if defined(HG_ELF) && defined(APP_EBOOT) && !defined(SIMULATION)
/* NEU 1.7 (Punkt 6, Konsole 07.12.2026 23:13: der 1.6-Hintergrund lief schon, die App 1.5 kam danach dazu - erstes Öffnen zeigte App 1.5):
 * taucht die App erst auf, während diese ELF schon läuft, wird ihr Update gleich vorgemerkt wie beim Start (app_erneuern_spaeter) - die
 * Hauptschleife erneuert die Dateien, sobald die App nachweislich nicht läuft. Ist die App neuer oder nicht unsere, bleibt alles. */
static __attribute__((unused)) void app_update_vormerken(const char *wann)
{
    if (app_erneuern_spaeter || !app_ist_da() || app_ist_aktuell()) return;
    char av[32] = "";
    int v = app_version_vgl(av, sizeof av);
    if (v < 0) { if (v == -1) selbstweg_log("App-Update (%s): die App hat schon die neuere Version %s - nichts vorgemerkt", wann, av); return; }
    app_erneuern_spaeter = 1; snprintf(app_erneuern_von, sizeof app_erneuern_von, "%s", av[0] ? av : "(ohne Version)");
    selbstweg_log("App-Update (%s): App %s -> %s vorgemerkt - die Dateien werden erneuert, sobald die App nicht läuft", wann, app_erneuern_von, APP_VERSION);
    klog_printf("PS5 Cleanup: App-Update (%s) von %s auf %s vorgemerkt\n", wann, app_erneuern_von, APP_VERSION);
}
#else
static __attribute__((unused)) void app_update_vormerken(const char *wann) { (void)wann; }
#endif

/* NEU 1.0.6 (Kacheltest 28.10.2026 14:35): Das Fenster der Kachel gehört zur Systemoberfläche (kein eigenes App-
 * Fenster, im Protokoll kein launchApp) und blieb über PS5 Cleanup stehen. Die Seite schließt sich deshalb selbst;
 * klappt das nicht, sagt sie, wie man sie schließt. */
static const char ANTWORT[] =
    "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"
    "<!doctype html><html><head><meta charset=\"utf-8\"><title>PS5 Cleanup</title></head>"
    "<body style=\"background:#0b1020;color:#fff;font:34px sans-serif;text-align:center;padding-top:18%\">"
    "PS5 Cleanup startet ...<br><br><span style=\"font-size:26px;color:#9fb4ff\">"
    "Bleibt dieses Fenster stehen: Kreis-Taste dr&uuml;cken.<br>If this window stays open: press Circle.</span>"
    "<script>function zu(){try{window.close();}catch(e){}try{window.open('','_self').close();}catch(e){}}"
    "setTimeout(zu,1500);setTimeout(zu,4000);</script></body></html>";

/* NEU 2.0 (Prüfung 746 P3-2): ab FW 14.00 ohne kstuff startet die Kachel keine Oberfläche - die Seite sagt das, statt "startet" */
static const char ANTWORT_14[] =
    "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"
    "<!doctype html><html><head><meta charset=\"utf-8\"><title>PS5 Cleanup</title></head>"
    "<body style=\"background:#0b1020;color:#fff;font:30px sans-serif;text-align:center;padding-top:14%\">"
    "PS5 Cleanup l&auml;uft im Hintergrund.<br><br><span style=\"font-size:24px;color:#9fb4ff\">"
    "Ab Firmware 14.00 braucht das Bild am Fernseher kstuff: bitte kstuff laden, danach PS5 Cleanup noch einmal laden. Bis dahin im Browser "
    "am PC oder Handy bedienen: http://&lt;IP der PS5&gt;:9100<br><br>"
    "PS5 Cleanup is running in the background. From firmware 14.00 the picture on the TV needs kstuff: please load kstuff, then load "
    "PS5 Cleanup again. Until then use a browser on your PC or phone: http://&lt;IP of the PS5&gt;:9100<br><br>"
    "Kreis-Taste schlie&szlig;t dieses Fenster. / Press Circle to close this window.</span></body></html>";

/* NEU 1.0.6: einen laufenden Hintergrundteil bitten, sich zu beenden (nur 127.0.0.1) */
static void bitte_beenden(void)
{
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(KACHEL_PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!connect(c, (struct sockaddr *)&a, sizeof a)) {
        static const char B[] = "GET /ps5cleanup-ende HTTP/1.0\r\n\r\n";
        (void)send(c, B, sizeof B - 1, 0);
        char p[64]; (void)recv(c, p, sizeof p, 0);
    }
    close(c);
}

/* NEU 1.0.6 (Review 30.10.2026): Entfernt sich ein laufender Hintergrundteil gerade selbst, darf ein erneuter Start nichts anfassen
 * (sonst legte er Kachel/Startordner neu an, während sie entfernt werden). 1 = ja, er entfernt sich gerade */
static int entfernt_sich_gerade(void)
{
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return 0;
    struct timeval z = { 3, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &z, sizeof z); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(KACHEL_PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int ja = 0;
    if (!connect(c, (struct sockaddr *)&a, sizeof a)) {
        static const char B[] = "GET /ps5cleanup-status HTTP/1.0\r\n\r\n";
        (void)send(c, B, sizeof B - 1, 0);
        char p[512]; size_t n = 0;
        for (;;) { ssize_t r = recv(c, p + n, sizeof p - 1 - n, 0); if (r <= 0) break; n += (size_t)r; if (n >= sizeof p - 1) break; }
        p[n] = 0;
        ja = strstr(p, "PS5CLEANUP-ENTFERNT-SICH") != NULL;
    }
    close(c);
    return ja;
}

/* NEU 1.0.6: die abschließende Entfernung läuft in einem eigenen Faden - der Hauptteil beantwortet derweil Anfragen
 * (Kachel, erneuter Start), damit niemand Kachel oder Startordner während der Entfernung neu anlegt (Review 30.10.2026) */
typedef struct { int kachel, start, m2_bleibt; volatile int fertig; char erg[1200]; } entfernung_t;
static void *entfernung_faden(void *x)
{
    entfernung_t *e = x;
    selbstweg_ausfuehren(e->kachel, e->start, e->m2_bleibt, e->erg, sizeof e->erg);
    e->fertig = 1;
    return NULL;
}

/* Kachel im eigenen Faden einrichten (Zeitgrenze im Hauptteil) */
typedef struct { volatile int fertig; int k; int sony; char text[512]; int spaet; } kachel_auftrag;
static void *kachel_faden(void *x)
{
    kachel_auftrag *a = x;
    int k = kachel_einrichten(kachel_icon, (size_t)(kachel_icon_ende - kachel_icon), &a->sony, a->text, sizeof a->text);
    pthread_mutex_lock(&sb_m);
    a->k = k; a->fertig = 1;
    if (a->spaet) {   /* NEU 1.6 (Codex 611, P2): der Hauptfaden hat nach 20 s aufgegeben - das Ergebnis trotzdem in den Startbericht */
        if (k != KACHEL_SCHON_DA) sb_add_frei(a->text);
        if (kachel_zusatz()[0]) {
            char t[900]; snprintf(t, sizeof t, SWT("Sonys Installationsdienst hat dabei auch diese App-Ordner ohne Kachel eingetragen (sie haben jetzt eine Kachel): %s",
                                                   "Sony's installation service also registered these app folders without a tile (they have a tile now): %s"), kachel_zusatz());
            sb_add_frei(t);
        }
    }
    pthread_mutex_unlock(&sb_m);
    return NULL;
}

#include "kstuff_ruhe.h"
/* Prüfung 758: geht die App-Kachel auf, wenn man sie drückt? Bis 13.60 genügt einer der Helfer (wie 1.9), ab 14.00 braucht sie ShadowMount+ UND kstuff */
__attribute__((unused)) static int app_startbar(char *h, size_t n) { return app_helfer(h, n) > 0 && (kachel_firmware() < 1400 || (app_sm_laeuft() > 0 && app_kstuff_alter() >= 0)); }
/* vor jedem Öffnen der App (Prüfung 757 B3: kstuff kann auch nach unserem Start geladen worden sein). Rückgabe: Sekunden, die noch fehlen */
static int kstuff_rest(int *alter)
{
    const int ruhe = kernel_get_fw_version() >= 0x14000000u ? KSTUFF_RUHE_14_S : KSTUFF_RUHE_S;
    const int ka = app_kstuff_alter();
    if (alter) *alter = ka;
    return ka >= 0 && ka < ruhe ? ruhe - ka : 0;
}
int main(void)
{
#ifdef SYS_thr_set_name
    /* NEU 1.6 (#997, da_Chris86 06.12.2026: "ps5upload macht das auch"): vom ELF-Loader gestartet heißt jeder Payload "payload.elf" - andere
     * Werkzeuge (und Payload-Verwalter) beenden "ihre" alte Kopie an diesem Namen. Wie ps5upload (v5.31.0) und PS5 Cooling & System Center
     * (main.c: SYS_thr_set_name setzt auf der PS5 den Prozessnamen ki_comm) bekommt der Startteil seinen eigenen Namen. Die Endung ".elf"
     * lassen Payload-Verwalter in ihren Listen stehen. */
    syscall(SYS_thr_set_name, -1, "ps5cleanup.elf");
#endif
    signal(SIGPIPE, SIG_IGN);
    { int sp = 4; if (sceSystemServiceParamGetInt(1, &sp) == 0) SW_EN = sp != 4; }   /* NEU 1.1: 1 = Systemsprache, 4 = Deutsch */
    if (sceUserServiceInitialize(0)) { melde(SWT("PS5 Cleanup: UserService nicht verfügbar.", "PS5 Cleanup: UserService not available.")); return 1; }
    kernel_set_ucred_authid(-1, 0x4801000000000013L);     /* wie websrv sys_init (Weg A) */
#ifdef HG_ELF
    /* NEU 2.0 (Prüfung 773 P2): erst prüfen, dann handeln. Ist die Datei beschädigt (z. B. abgebrochen kopiert), darf sie weder die App erneuern noch einen
     * laufenden Hintergrund ablösen - sonst stünde der Nutzer ohne beides da */
    if (!gp_heil(hintergrund_elf, (size_t)(hintergrund_elf_ende - hintergrund_elf)) || !app_teile_heil()) {
        klog_printf("PS5 Cleanup: Startdatei beschädigt (Prüfsumme) - nichts verändert\n");
        melde(SWT("PS5 Cleanup: Diese Datei ist beschädigt - bitte PS5 Cleanup noch einmal herunterladen. Es wurde nichts verändert.",
                  "PS5 Cleanup: this file is damaged - please download PS5 Cleanup again. Nothing was changed."));
        sceUserServiceTerminate();
        return 1;
    }
    klog_printf("PS5 Cleanup: Startdatei geprüft, vollständig\n");
#endif
    {   /* NEU 1.9 (Konsolentest .102 18.12.2026, Kernel-Absturz): kstuff braucht nach seinem Start einige Sekunden für seinen FPKG-Patch;
         * öffnet in der Zeit eine App (unsere Oberfläche), kann Sonys App-Wechsel hängen bleiben. Darum bis 20 s nach dem kstuff-Start warten. */
        /* NEU 2.0 (F-021, 27.12.2026): ab 14.00 richtet sich kstuff rund 52 s lang ein; öffnet in der Zeit eine App, stürzt die Konsole ab (zweimal auf
         * der .43 mit einer fremden App). Ab 14.00 öffnet diese ELF die App PS5 Cleanup selbst - darum dort bis 55 s nach dem kstuff-Start warten. */
        int ka = -1; const int rest = kstuff_rest(&ka);
        if (ka >= 0) klog_printf("PS5 Cleanup: kstuff läuft seit %d s\n", ka);
        if (rest > 0) {
            char t[240]; snprintf(t, sizeof t, SWT("PS5 Cleanup: kstuff wurde gerade gestartet - PS5 Cleanup wartet noch %d s, bis es fertig ist.",
                                                   "PS5 Cleanup: kstuff has just been started - PS5 Cleanup waits %d s until it has finished."), rest);
            melde(t); klog_printf("%s\n", t); sb_add(t);
            sleep((unsigned)rest);
        }
    }
    if (entfernt_sich_gerade()) {
        melde(SWT("PS5 Cleanup entfernt sich gerade - bitte warten, bis die Benachrichtigung kommt, und erst danach neu laden.", "PS5 Cleanup is removing itself - please wait for the notification before loading it again."));
        sceUserServiceTerminate();
        return 1;
    }
    /* NEU 1.4: ist die App da (PSCL00001 in /data/homebrew), legt die ELF keine eigene Web-Kachel an - gleiche Kennung, es gibt immer
     * nur eine Kachel "PS5 Cleanup". Läuft dazu kstuff oder ShadowMount, ist die App die Oberfläche (nur der Hintergrund startet). */
    /* NEU 1.4 (PS5-Test 23.11.2026): zählt nur mit eingetragener App-Kachel - sind nur die Dateien da (z. B. nur kstuff, das keine Kachel
     * einträgt), bleibt alles wie 1.3 mit eigener Kachel */
    {   /* NEU 1.4: App per FTP kopiert - Start-Recht setzen (nur eigener Ordner); NEU 1.6: in den Startbericht */
        int rn = app_startrecht_setzen();
        if (rn > 0) { char t[200]; snprintf(t, sizeof t, SWT("App PS5 Cleanup: Start-Recht bei %d eigenen Dateien/Ordnern gesetzt (/data/homebrew/PSCL00001).",
                                                            "App PS5 Cleanup: start permission set on %d of its own files/folders (/data/homebrew/PSCL00001)."), rn); sb_add(t); }
    }
#if defined(HG_ELF) && defined(APP_EBOOT) && !defined(SIMULATION)
    /* NEU 1.5 (da_Chris86 02.12.2026, Arbeitsplan Punkt 7: "Das soll die App alleine machen können"): die neueste Version gewinnt.
     * Ist die installierte App älter (oder dieselbe Version, aber andere Dateien), bringt diese ELF sie auf ihren Stand - ohne
     * Nachfrage, nur die eigenen Dateien in /data/homebrew/PSCL00001 (app_dateien_schreiben). Ist die App neuer, ändert diese ältere
     * ELF nichts und startet nicht - die Kachel öffnet die neuere Version. Die ELF in der App erneuert der Hintergrund (app_elf_nachlegen). */
    if (app_ist_da() && !app_ist_aktuell()) {
        char av[32] = "", t[600] = "";
        int v = app_version_vgl(av, sizeof av);
        if (v == -1) {
            char m[400]; snprintf(m, sizeof m, SWT("PS5 Cleanup: In der App ist schon die neuere Version %s - diese ELF (%s) ändert nichts. Bitte die Kachel PS5 Cleanup öffnen.",
                                                    "PS5 Cleanup: the app already has the newer version %s - this ELF (%s) changes nothing. Please open the PS5 Cleanup tile."), av, APP_VERSION);
            klog_printf("%s\n", m); melde(m);
            sceUserServiceTerminate();
            return 0;
        }
        if (v >= 0 && app_prozess() != -1) {
            /* NEU 1.6 (PS5-Test da_Chris86 06.12.2026 18:57/18:58: die 1.5-ELF erneuerte die Dateien der LAUFENDEN 1.4-App, eine Minute
             * später stürzte deren Anzeige ab): läuft die App (oder ist das nicht feststellbar), werden ihre Dateien jetzt NICHT getauscht.
             * Der Hintergrund erneuert sie, sobald die App nachweislich geschlossen ist (Hauptschleife, app_erneuern_spaeter). */
            app_erneuern_spaeter = 1; snprintf(app_erneuern_von, sizeof app_erneuern_von, "%s", av[0] ? av : "(ohne Version)");
            char m[500]; snprintf(m, sizeof m, SWT("PS5 Cleanup: Die App wird auf Version %s aktualisiert, sobald du sie schließt. Bitte die App schließen und die Kachel neu öffnen.",
                                                   "PS5 Cleanup: the app will be updated to version %s as soon as you close it. Please close the app and open the tile again."), APP_VERSION);
            klog_printf("%s\n", m); melde(m); sb_add(m + 13);
        } else if (v >= 0) {
            int lief = 0;
            int r = app_dateien_schreiben(t, sizeof t);
            klog_printf("PS5 Cleanup: App von %s auf %s aktualisiert -> %d %s\n", av[0] ? av : "(ohne Version)", APP_VERSION, r, t);
            char m[700];
            if (r > 0) snprintf(m, sizeof m, lief ? SWT("PS5 Cleanup: App auf Version %s aktualisiert - bitte die App schließen und die Kachel neu öffnen.", "PS5 Cleanup: app updated to version %s - please close the app and open the tile again.")
                                                 : SWT("PS5 Cleanup: App auf Version %s aktualisiert.", "PS5 Cleanup: app updated to version %s."), APP_VERSION);
            else snprintf(m, sizeof m, SWT("PS5 Cleanup: App ließ sich nicht aktualisieren - %s", "PS5 Cleanup: could not update the app - %s"), t);
            melde(m); sb_add(m + 13);   /* NEU 1.6: ohne "PS5 Cleanup: " */
        }
    }
#endif
    /* NEU 2.0 (27.12.2026): die ELF installiert ab 14.00 die App nicht mehr von selbst (B16 vom 26.12. entfällt) - sie zeigt ihr eigenes Bild
     * wie bis 13.60. Eine früher angelegte Web-Kachel (Sony startet sie ab 14.00 nicht) wird ausgetragen, sonst stünde eine tote Kachel da. */
#if defined(HG_ELF) && !defined(SIMULATION)
    if (ab_14() && !app_ist_da()) {
        struct stat tk;
        if (stat("/user/app/" APP_ID "/.ps5cleanup_kachel", &tk) == 0) { char g[400] = ""; int rk = selbstweg_kachel(g, sizeof g);
            klog_printf("PS5 Cleanup: alte eigene Web-Kachel ausgetragen (startet ab 14.00 nicht) -> %d %s\n", rk, g); }
    }
#endif
    int app_da = app_ist_da() && app_kachel_eingetragen();
#ifdef HG_ELF
    /* NEU 1.4-2.0 (Codex-Prüfung 538, P1): läuft die App gerade (sie hat diese ELF selbst gestartet), ist sie die Oberfläche - auch
     * ohne kstuff/ShadowMount; sonst würde eine zweite Oberfläche die App beenden */
    { char h[32] = ""; int ap = app_da ? app_prozess() : -1; app_modus = app_da && (app_helfer(h, sizeof h) > 0 || ap > 0); app_lief = ap > 0;
      /* NEU 2.0 (27.12.2026): ab 14.00 öffnet die ELF die App selbst (unten) - das geht nur mit ShadowMount+ (App-Ordner) und kstuff. Fehlt eins,
       * zeigt die ELF ihr eigenes Bild (mit kstuff) bzw. den Hinweis (ohne kstuff) statt einer Kachel, die nicht aufgeht */
      if (app_modus && ap <= 0 && ab_14() && (app_sm_laeuft() <= 0 || app_kstuff_alter() < 0)) app_modus = 0;
      if (ap > 0 && !h[0]) snprintf(h, sizeof h, "App läuft");
      { char ep[400]; if (app_eboot_pfade(ep, sizeof ep) > 0) klog_printf("PS5 Cleanup: laufende Apps: %s (App PS5 Cleanup: %d)\n", ep, ap); }
      klog_printf("PS5 Cleanup: App %s, Helfer %s -> %s\n", app_da ? "da (Kachel eingetragen)" : (app_ist_da() ? "Dateien da, aber keine App-Kachel" : "nicht da"), h[0] ? h : "keiner", app_modus ? "App-Betrieb (nur Hintergrund)" : "wie 1.3"); }
#endif
    /* NEU 1.4: im App-Betrieb legt die ELF auch keinen Startordner (PSCL00002) an - sonst gäbe es eine zweite Kachel unter Spiele */
    if (app_modus) klog_printf("PS5 Cleanup: App-Betrieb - kein eigener Startordner\n");
#ifdef SO_MIT_APP
    else if (ui_prozess() != -1) klog_printf("PS5 Cleanup: Oberfläche läuft noch (oder unklar) - ihr Startordner wird erst vor ihrem nächsten Start erneuert\n");   /* NEU 1.8, Prüfung 672 P2-2 */
#endif
    else if (ohne_vollbild()) klog_printf("PS5 Cleanup: FW %u - jetzt kein eigener Startordner %s (nicht startbar)\n", kachel_firmware(), SO_DIR_TEXT);   /* NEU 2.0 */
    else {   /* NEU 1.0.6: eigener Startordner statt fremder Platzhalter-App (startordner.h) */
        char text[400]; int umgehaengt = 0;
        int r = start_startordner(text, sizeof text, &umgehaengt);
        klog_printf("PS5 Cleanup: Startordner %s -> %d (umgehängt %d) %s\n", SO_DIR_TEXT, r, umgehaengt, text);
        if (r) { char t[480]; snprintf(t, sizeof t, "PS5 Cleanup: %s", text[0] ? text : SWT("Startordner nicht bereit - Start nicht möglich.", "Start folder not ready - cannot start.")); melde(t); return 1; }
        if (text[0]) { char t[480]; snprintf(t, sizeof t, "PS5 Cleanup: %s", text); melde(t); }
        if (text[0]) { char t[480]; snprintf(t, sizeof t, SWT("Startordner %s: %s", "Start folder %s: %s"), SO_DIR_TEXT, text); sb_add(t); }   /* NEU 1.6 */
        if (umgehaengt) sb_add(SWT("/system_ex wurde beschreibbar gemacht (für den eigenen Startordner) und bleibt es bis zum nächsten Neustart der PS5.",
                                   "/system_ex was made writable (for the own start folder) and stays so until the next restart of the PS5."));   /* NEU 1.6 */
    }

    /* Kachel immer prüfen/einrichten - auch wenn schon ein Hintergrundteil läuft (Codex-Prüfung 26) */
    if (app_da) klog_printf("PS5 Cleanup: App ist installiert - keine eigene Web-Kachel\n");
    else if (ab_14()) klog_printf("PS5 Cleanup: FW %u - keine eigene Web-Kachel (Sony startet sie ab 14.00 nicht, B16)\n", kachel_firmware());
    else {   /* Codex-Hinweis 29.10.2026 22:11: Sonys Dienst kann bei Initialisierung/Eintrag hängen - höchstens 20 s, dann ohne Kachel weiter */
        static kachel_auftrag ka;
        memset(&ka, 0, sizeof ka);
        pthread_t th;
        if (pthread_create(&th, NULL, kachel_faden, &ka) == 0) {
            pthread_detach(th);
            for (int i = 0; i < 200 && !ka.fertig; i++) usleep(100000);
        } else kachel_faden(&ka);
        pthread_mutex_lock(&sb_m); int ka_fertig = ka.fertig; if (!ka_fertig) ka.spaet = 1; pthread_mutex_unlock(&sb_m);   /* NEU 1.6 (Codex 611) */
        if (!ka_fertig) melde(SWT("PS5 Cleanup: Sonys Installationsdienst antwortet nicht (20 s) - die Kachel wird diesmal nicht geprüft.", "PS5 Cleanup: Sony's installation service does not respond (20 s) - the tile is not checked this time."));
        else if (ka.k != KACHEL_SCHON_DA) { char t[600]; snprintf(t, sizeof t, "PS5 Cleanup: %s", ka.text); melde(t); sb_add(ka.text); }   /* NEU 1.6: Startbericht */
        else klog_printf("PS5 Cleanup: %s\n", ka.text);
        if (ka_fertig && kachel_zusatz()[0]) {   /* NEU 1.6 (da_Chris86 06.12.2026 11:20): nachweisbar, was Sonys AppInstallAll mit eingetragen hat */
            char t[900]; snprintf(t, sizeof t, SWT("Sonys Installationsdienst hat dabei auch diese App-Ordner ohne Kachel eingetragen (sie haben jetzt eine Kachel): %s",
                                                   "Sony's installation service also registered these app folders without a tile (they have a tile now): %s"), kachel_zusatz());
            sb_add(t);
        }
#ifdef KACHEL_PROBE
        probe_zeile("==== Kachel-Probe 1.4 (Bau " __DATE__ " " __TIME__ "): Firmware %u, Startkennung %s, Kachel: %s (Sony 0x%08X)", kachel_firmware(), SO_ID,
                    ka.fertig ? ka.text : "keine Antwort", (unsigned)ka.sony);
        probe_waechter_starten();
        melde("PS5 Cleanup TEST (Kachel-Probe): PS-Taste drücken - wie heißt PS5 Cleanup im Wechsler? Dann Home und die Kachel PS5 Cleanup drücken.");
#endif
    }

    /* NEU 1.0.6: Läuft schon ein Hintergrundteil (z. B. ältere Fassung nach einem Update), wird er gebeten, sich zu
     * beenden ("/ps5cleanup-ende"), damit die Kachel ab jetzt von dieser Fassung bedient wird. Ältere Fassungen ohne
     * diese Bitte bleiben - dann startet dieser Aufruf nur die Oberfläche (wie bisher). */
    int s = -1, lauscht = 0;
    for (int versuch = 0; versuch < 6 && !lauscht; versuch++) {
        if (versuch) { bitte_beenden(); usleep(700000); }
        s = socket(AF_INET, SOCK_STREAM, 0);
        int ein = 1;
        struct sockaddr_in a; memset(&a, 0, sizeof a);
        a.sin_family = AF_INET; a.sin_port = htons(KACHEL_PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (s >= 0) setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &ein, sizeof ein);
        lauscht = s >= 0 && !bind(s, (struct sockaddr *)&a, sizeof a) && !listen(s, 4);
        if (!lauscht && s >= 0) { close(s); s = -1; }
    }
    if (!lauscht) {                                       /* alter Hintergrundteil bleibt (oder Port belegt) */
        if (startbericht_n) {   /* NEU 1.6 (Codex 611, P2): was DIESER Start verändert hat, dem laufenden Hintergrundteil nachmelden */
            int c = socket(AF_INET, SOCK_STREAM, 0);
            struct sockaddr_in a2; memset(&a2, 0, sizeof a2);
            a2.sin_family = AF_INET; a2.sin_port = htons(KACHEL_PORT); a2.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            struct timeval zt = { 2, 0 };
            if (c >= 0) { setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &zt, sizeof zt); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &zt, sizeof zt); }
            if (c >= 0 && !connect(c, (struct sockaddr *)&a2, sizeof a2)) {
                char m[1000]; int ml = snprintf(m, sizeof m, "POST /ps5cleanup-startbericht-dazu HTTP/1.0\r\n\r\n%.*s", 900, startbericht);
                if (ml > 0) (void)send(c, m, (size_t)(ml < (int)sizeof m ? ml : (int)sizeof m - 1), 0);
                char x[64]; (void)recv(c, x, sizeof x, 0);
                klog_printf("PS5 Cleanup: Startbericht an den laufenden Hintergrundteil nachgemeldet (%zu Byte)\n", startbericht_n);
            }
            if (c >= 0) close(c);
        }
#ifdef HG_ELF
        int r = app_modus ? hintergrund_starten(0) < 0 : oberflaeche_starten();   /* NEU 1.4: App-Betrieb - nur der Hintergrund; sonst wie 1.3 */
#else
        int r = oberflaeche_starten();
#endif
        sceUserServiceTerminate();
        return r ? 1 : 0;
    }

#ifdef HG_ELF
    if (app_modus) {
        int hs = hintergrund_starten(ab_14() && !app_lief);   /* B16: läuft er schon, keine Meldung - die App geht gleich auf */
        if (hs >= 0 && !app_lief && ab_14()) {   /* NEU 2.0 (B16): ab 14.00 öffnet die ELF die App selbst - sonst sähe der Nutzer nichts */
            usleep(800000);   /* der Hintergrund lauscht schon (hintergrund_starten wartet darauf bzw. er lief schon) */
            for (int r; (r = kstuff_rest(NULL)) > 0; ) { klog_printf("PS5 Cleanup: kstuff ist noch jung - App erst in %d s öffnen\n", r); sleep((unsigned)r); }   /* Prüfung 757 B3 */
            int e = app_oeffnen();
            klog_printf("PS5 Cleanup: B16 App öffnen -> 0x%08X\n", (unsigned)e);
            if (e >= 0) melde(SWT("PS5 Cleanup öffnet sich als App. Künftig startest du es auch über die Kachel PS5 Cleanup.",
                                  "PS5 Cleanup is opening as an app. From now on you can also start it with the PS5 Cleanup tile."));
            else melde(SWT("PS5 Cleanup ist bereit - bitte die Kachel PS5 Cleanup öffnen.", "PS5 Cleanup is ready - please open the PS5 Cleanup tile."));
        } else if (hs == 0 && !app_lief) melde(SWT("PS5 Cleanup ist bereit - die Kachel PS5 Cleanup öffnet die App.", "PS5 Cleanup is ready - the PS5 Cleanup tile opens the app."));   /* NEU 1.4 */
    }
    else oberflaeche_starten();   /* wie 1.3 (Rettungsanker) */
#else
    oberflaeche_starten();
#endif
    klog_printf("PS5 Cleanup: Hintergrundteil läuft (Prozess %d), wartet auf 127.0.0.1:%d\n", (int)getpid(), KACHEL_PORT);

    time_t zuletzt = time(NULL);
    /* NEU 1.0.6: Auftrag zur Selbstentfernung (da_Chris86 29.10.2026 23:08) */
    int auftrag = 0, a_kachel = 0, a_start = 0, a_m2_bleibt = 0, neustart = 0;   /* neustart: 1 = neu starten */
    int hinweis = 0, hinweis_en = 0;   /* NEU 1.0.7: ○ Beenden am Ende - Hinweis "bei Gelegenheit neu starten" anhängen */
    pid_t gesehen = 0; time_t auftrag_seit = 0, zuletzt_gemeldet = 0, weg_seit = 0, unklar_seit = 0;
    static entfernung_t ent; int ent_laeuft = 0;
    for (;;) {
        time_t jetzt = time(NULL);
#ifdef HG_ELF
        if (hg_kind > 0 && waitpid(hg_kind, NULL, WNOHANG) == hg_kind) { klog_printf("PS5 Cleanup: Hintergrund (Prozess %d) beendet\n", (int)hg_kind); hg_kind = 0; }
#endif
#if defined(HG_ELF) && defined(APP_EBOOT) && !defined(SIMULATION)
        /* NEU 1.6: aufgeschobenes App-Update - erst wenn die App nachweislich nicht mehr läuft (-1; -2 = unklar: weiter warten) */
        if (app_erneuern_spaeter) {
            static time_t app_erneuern_zuletzt = 0;
            if (jetzt != app_erneuern_zuletzt && app_prozess() == -1) {
                app_erneuern_zuletzt = jetzt;
                app_erneuern_spaeter = 0;
                char t[600] = "", m[700];
                int r = app_dateien_schreiben(t, sizeof t);
                klog_printf("PS5 Cleanup: App (geschlossen) von %s auf %s aktualisiert -> %d %s\n", app_erneuern_von, APP_VERSION, r, t);
                if (app_prozess() != -1) {   /* Codex 613 (P2): währenddessen wieder geöffnet - Stand evtl. gemischt: nach dem Schließen nochmal */
                    app_erneuern_spaeter = 1;
                    melde(SWT("PS5 Cleanup: Die App wurde während der Aktualisierung geöffnet - bitte schließen; sie wird dann noch einmal aktualisiert.",
                              "PS5 Cleanup: the app was opened during the update - please close it; it will then be updated once more."));
                } else {
                if (r > 0) snprintf(m, sizeof m, SWT("PS5 Cleanup: App auf Version %s aktualisiert - die Kachel öffnet jetzt die neue Version.", "PS5 Cleanup: app updated to version %s - the tile now opens the new version."), APP_VERSION);
                else snprintf(m, sizeof m, SWT("PS5 Cleanup: App ließ sich nicht aktualisieren - %s", "PS5 Cleanup: could not update the app - %s"), t);
                melde(m); sb_add(m + 13);
                }
            }
        }
#endif
#ifdef HG_ELF
        /* NEU 1.4-2.0 (26.11.2026, da_Chris86: "die App soll genauso wie die 11 funktionieren"): die laufende App darf bei Sony erst
         * dasselbe wie die 11 (Bilder/Videos loeschen ueber sceContentDeleteByPath), wenn ihre Rechte angehoben sind. Die 11 hebt die
         * Rechte ihrer eigenen Oberflaeche an (start_hbldr.c -> elfldr_raise_privileges); hier tut der Hauptteil dasselbe fuer die
         * App-Oberflaeche (PSCL00001). Nur im App-Betrieb, nur fuer unsere eigene App, einmal je Prozess (hoechstens 1x/s). */
        if (app_modus) {
            static pid_t app_recht_pid = 0, app_recht_gesehen = 0;
            static time_t app_recht_zuletzt = 0;
            if (jetzt != app_recht_zuletzt) {
                app_recht_zuletzt = jetzt;
                int ap = app_prozess();
                /* NEU 1.8 (PS5-Test .102 13.12.2026 14:04:27): erst anheben, wenn derselbe Prozess schon beim vorigen Durchgang (>= 1 s)
                 * da war - mitten im Start (vor dem Laden des Programms) angehoben, stürzte die Oberfläche sofort ab (SIGSEGV, Sprung nach 0) */
                int stabil = ap > 0 && (pid_t)ap == app_recht_gesehen;
                app_recht_gesehen = ap > 0 ? (pid_t)ap : 0;
                if (stabil && (pid_t)ap != app_recht_pid) {
                    int r = app_rechte_anheben((pid_t)ap);
                    klog_printf("PS5 Cleanup: Rechte der App-Oberflaeche (Prozess %d) angehoben -> %d (0 = ok; damit darf die App Bilder/Videos loeschen wie die 11)\n", ap, r);
                    if (r == 0) app_recht_pid = (pid_t)ap;
                }
            }
        }
#ifdef SO_MIT_APP
        if (!app_modus) {   /* NEU 1.8: ebenso für die Oberfläche der ELF - sie ist dasselbe App-Programm, nur aus dem eigenen Startordner */
            static pid_t ui_recht_pid = 0, ui_recht_gesehen = 0;
            static time_t ui_recht_zuletzt = 0;
            if (jetzt != ui_recht_zuletzt) {
                ui_recht_zuletzt = jetzt;
                pid_t up = ui_prozess();
                int stabil = up > 0 && up == ui_recht_gesehen;   /* wie oben: nicht mitten im Programmstart */
                ui_recht_gesehen = up > 0 ? up : 0;
                if (stabil && up != ui_recht_pid) {
                    int r = app_rechte_anheben(up);
                    klog_printf("PS5 Cleanup: Rechte der Oberflaeche %s (Prozess %d) angehoben -> %d\n", SO_ID, (int)up, r);
                    if (r == 0) ui_recht_pid = up;
                }
            }
        }
#endif
#endif
#ifdef HG_ELF
        {   /* NEU 1.4: eben als App installiert - ist die Oberfläche (wie 1.3) beendet, ab jetzt nur noch der Hintergrund für die App */
            static time_t ui_weg_seit = 0;
            static time_t app_pruef = 0, wart_bis = 0;
            static int uebergabe_versucht = 0;   /* Codex 534: Übergabe je ELF-Start nur einmal */
            /* NEU 1.4: die App taucht erst nach der ELF auf (Nutzer kopiert sie später) - dann gibt die ELF ihre Web-Kachel und den
             * Startordner ab (gleiche Kennung PSCL00001, sonst Kollision mit ShadowMount) und der Hintergrund bedient die App */
            if (!app_wechsel && !app_modus && !auftrag && !uebergabe_versucht && jetzt - app_pruef >= 10) {
                app_pruef = jetzt;
                char h0[32] = "";
                app_startrecht_setzen();
                if (app_ist_da() && app_mount_lnk_da() && app_startbar(h0, sizeof h0)) app_wechsel = 2;
            }
            if (app_wechsel == 3 && !app_modus && !auftrag) {   /* wartet auf ShadowMount, ohne den Port 9099 zu blockieren */
                char h[32] = "";
                if (app_ist_da() && app_kachel_eingetragen() && app_startbar(h, sizeof h)) {
                    app_modus = 1; app_wechsel = 0;
                    app_update_vormerken("Übergabe an die App");   /* NEU 1.7 (Punkt 6) */
                    if (hintergrund_starten(0) == 0) melde(SWT("PS5 Cleanup ist bereit - die Kachel PS5 Cleanup öffnet jetzt die App.", "PS5 Cleanup is ready - the PS5 Cleanup tile now opens the app."));
                } else if (jetzt >= wart_bis) { selbstweg_log("Übergabe an die App: ShadowMount hat die App-Kachel nicht eingetragen - die ELF bleibt, wie sie ist"); app_wechsel = 0; }
            } else if (app_wechsel && !app_modus && !auftrag) {
                if (ui_prozess() == -1) {
                    if (!ui_weg_seit) ui_weg_seit = jetzt;
                    if (jetzt - ui_weg_seit >= 3) {
                        char h[32] = "";
                        if (app_wechsel == 2) {
                            if (app_ist_da() && app_mount_lnk_da() && app_startbar(h, sizeof h)) {
                                char g[400] = "";
                                uebergabe_versucht = 1;
                                int rk = selbstweg_kachel(g, sizeof g);
                                selbstweg_log("Übergabe an die App: eigene Web-Kachel -> %d %s", rk, g);
                                if (rk >= 0) {   /* Startordner nur nach geglücktem Austragen entfernen */
                                    g[0] = 0;
                                    int rs = selbstweg_startordner(g, sizeof g);
                                    selbstweg_log("Übergabe an die App: eigener Startordner -> %d %s", rs, g);
                                    app_wechsel = 3; wart_bis = jetzt + 45;
                                } else app_wechsel = 0;
                            } else app_wechsel = 0;
                        } else {
                            if (app_ist_da() && app_kachel_eingetragen() && app_startbar(h, sizeof h)) {
                                app_modus = 1;
                                app_update_vormerken("Übergabe an die App");   /* NEU 1.7 (Punkt 6) */
                                if (hintergrund_starten(0) == 0) melde(SWT("PS5 Cleanup ist bereit - die Kachel PS5 Cleanup öffnet jetzt die App.", "PS5 Cleanup is ready - the PS5 Cleanup tile now opens the app."));
                            }
                            app_wechsel = 0;
                        }
                    }
                } else ui_weg_seit = 0;
            }
        }
#endif
        if (ent_laeuft && ent.fertig) {                    /* Entfernung abgeschlossen: Ergebnis melden, ggf. Neustart, beenden */
            if (hinweis) {                                 /* NEU 1.0.7: Hinweis nach ○ an die Abschlussmeldung anhängen */
                static char m[1500];
                /* da_Chris86 02.11.2026: nie mehr Datenbank-Neuaufbau - nur noch die Empfehlung, neu zu starten */
                const char *h = hinweis_en ? "A restart of the PS5 is recommended." : "Ein Neustart der PS5 wird empfohlen.";   /* 1.4 (da_Chris86 25.11.2026) */
                snprintf(m, sizeof m, "%s %s", ent.erg, h);
                melde(m);
            } else melde(ent.erg);                         /* Benachrichtigung + Kernel-Protokoll */
            close(s);
            if (neustart == 1) {
                sleep(3);
                int e = sceSystemServiceRequestReboot();
                selbstweg_log("Neustart der PS5 angefordert -> 0x%08X", (unsigned)e);
                if (e) melde(SWT("PS5 Cleanup: Der Neustart hat nicht geklappt - bitte über das PS5-Menü neu starten.", "PS5 Cleanup: the restart did not work - please restart via the PS5 menu."));
            }
            selbstweg_log("Hintergrundteil beendet sich");
            sceUserServiceTerminate();
            return 0;
        }
        if (auftrag && !ent_laeuft) {   /* nachweislich auf das Ende der Oberfläche warten (alle 0,5 s nachsehen) */
            pid_t p = laeuft_noch();   /* NEU 1.3: Oberfläche und Hintergrund */
            if (p > 0) {
                weg_seit = 0; unklar_seit = 0;
                if (p != gesehen) { gesehen = p; selbstweg_log("warte auf das Ende der Oberfläche (Prozess %d)", (int)p); zuletzt_gemeldet = jetzt; }
                else if (jetzt - zuletzt_gemeldet >= 120) { selbstweg_log("Oberfläche läuft noch (Prozess %d, seit %ld s)", (int)p, (long)(jetzt - auftrag_seit)); zuletzt_gemeldet = jetzt; }
            } else if (p == -1 && gesehen == 0) {          /* nachweislich warten: die Oberfläche muss vorher gesehen worden sein */
                unklar_seit = 0;
                if (jetzt - auftrag_seit > 10) {
                    selbstweg_log("ABGEBROCHEN: die Oberfläche (Prozess \"%s\") wurde nach dem Auftrag nie gefunden - ihr Ende ist nicht nachweisbar. Nichts entfernt.", UI_NAME);
                    melde(SWT("PS5 Cleanup: Selbstentfernung abgebrochen (Ende der Oberfläche nicht nachweisbar) - die Kachel bleibt.", "PS5 Cleanup: self-removal cancelled (end of the app could not be confirmed) - the tile stays."));
                    auftrag = 0; neustart = 0;
                }
            } else if (p == -1) {
                unklar_seit = 0;
                if (!weg_seit) weg_seit = jetzt;
                if (jetzt - weg_seit >= 3) {                   /* 3 s lang nicht mehr da: beendet (Review: nach Zeit, nicht nach Durchläufen) */
                    selbstweg_log("Oberfläche beendet (zuletzt gesehen: Prozess %d) - %ld s nach der Übernahme, beginne", (int)gesehen, (long)(jetzt - auftrag_seit));
                    memset(&ent, 0, sizeof ent); ent.kachel = a_kachel; ent.start = a_start; ent.m2_bleibt = a_m2_bleibt;
                    pthread_t th;
                    if (pthread_create(&th, NULL, entfernung_faden, &ent) == 0) { pthread_detach(th); ent_laeuft = 1; }
                    else { selbstweg_log("Faden für die Entfernung ließ sich nicht starten - Entfernung im Hauptteil"); entfernung_faden(&ent); ent_laeuft = 1; }
                }
            } else {                                       /* -2: nicht feststellbar */
                weg_seit = 0;
                if (!unklar_seit) unklar_seit = jetzt;
                if (jetzt - unklar_seit >= 60) {
                    selbstweg_log("ABGEBROCHEN: Prozessliste 60 s lang nicht lesbar - ob die Oberfläche beendet ist, ist unklar. Nichts entfernt.");
                    melde(SWT("PS5 Cleanup: Selbstentfernung abgebrochen (unklar, ob PS5 Cleanup beendet ist) - die Kachel bleibt.", "PS5 Cleanup: self-removal cancelled (unclear whether PS5 Cleanup has ended) - the tile stays."));
                    auftrag = 0; neustart = 0; unklar_seit = 0;
                }
            }
        }
        fd_set fds; FD_ZERO(&fds); FD_SET(s, &fds);
        struct timeval tw = { 0, 500000 };
        int bereit = select(s + 1, &fds, NULL, NULL, &tw);
        if (bereit < 0 && errno != EINTR) usleep(100000);  /* Review: nie Vollast bei einem Fehler */
        if (bereit <= 0) continue;                             /* Zeit um (oder unterbrochen) */
        int c = accept(s, NULL, NULL);
        if (c < 0) { if (errno == EINTR) continue; usleep(500000); continue; }
        struct timeval zeit = { 2, 0 };                    /* Codex-Prüfung 26: eine stumme Verbindung blockiert nie die Kachel */
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &zeit, sizeof zeit);
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &zeit, sizeof zeit);
        char puf[1024];
        ssize_t n = recv(c, puf, sizeof puf - 1, 0);
        puf[n > 0 ? n : 0] = 0;
        if (!strncmp(puf, "GET /ps5cleanup-startbericht", 28)) {   /* NEU 1.6 (Fundament): was der Start verändert hat - für das Protokoll */
            static int app_beendet_gemeldet;
            if (start_hbldr_beendet > 0 && !app_beendet_gemeldet) {
                app_beendet_gemeldet = 1;
                char t[200]; snprintf(t, sizeof t, SWT("Für den Vollbild-Start wurde die laufende App (Kennung 0x%x) beendet.",
                                                       "For the full-screen start the running app (ID 0x%x) was closed."), start_hbldr_beendet);
                sb_add(t);
            }
            static const char KOPF[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-STARTBERICHT\n";
            static char kopie[sizeof startbericht]; size_t kn;
            pthread_mutex_lock(&sb_m); kn = startbericht_n; memcpy(kopie, startbericht, kn); pthread_mutex_unlock(&sb_m);
            (void)send(c, KOPF, sizeof KOPF - 1, 0);
            if (kn) (void)send(c, kopie, kn, 0);
            close(c);
            continue;
        }
        if (!strncmp(puf, "POST /ps5cleanup-startbericht-dazu", 34)) {   /* NEU 1.6 (Codex 611, P2): ein weiterer Start derselben Fassung meldet nach */
            const char *b = strstr(puf, "\r\n\r\n");
            for (char *z = b ? (char *)b + 4 : NULL, *e; z && *z; z = e + 1) {
                e = strchr(z, '\n'); if (!e) break; *e = 0;
                if (*z) { char t[600]; snprintf(t, sizeof t, SWT("(erneuter Start) %s", "(restart) %s"), z); sb_add(t); }
            }
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-STARTBERICHT-OK";
            (void)send(c, JA, sizeof JA - 1, 0); close(c);
            continue;
        }
        if (!strncmp(puf, "GET /ps5cleanup-status", 22)) {      /* NEU 1.0.6 (Review): erneuter Start fragt nach */
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-ENTFERNT-SICH";
            static const char NORMAL[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-LAEUFT";
            (void)send(c, auftrag ? JA : NORMAL, (auftrag ? sizeof JA : sizeof NORMAL) - 1, 0); close(c);
            continue;
        }
        if (!strncmp(puf, "GET /ps5cleanup-selbstweg?", 26)) {   /* NEU 1.0.6: Auftrag der Oberfläche */
#ifdef SIMULATION
            static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-SIMULATION";
            (void)send(c, NEIN, sizeof NEIN - 1, 0); close(c);
            selbstweg_log("Auftrag abgelehnt - Simulation (hier wird nichts entfernt)");
            continue;
#else
            if (ent_laeuft) {                              /* Entfernung läuft schon - kein zweiter Auftrag */
                static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-ENTFERNT-SICH";
                (void)send(c, NEIN, sizeof NEIN - 1, 0); close(c);
                continue;
            }
            int k = strstr(puf, "kachel=1") != NULL || app_ordner_da(), st = strstr(puf, "start=1") != NULL;   /* NEU 1.4: die App gehört dazu (Kachel + Ordner) */
            {   /* NEU 1.0.7: Protokoll-Datei auf dem Stick (bis zum Leerzeichen/&), streng geprüft in selbstweg_protokoll_setzen */
                const char *pp = strstr(puf, "&prot="); size_t pn = 0;
                if (pp) { pp += 6; while (pp[pn] && pp[pn] != ' ' && pp[pn] != '&' && pp[pn] != '\r' && pp[pn] != '\n') pn++; }
                if (!auftrag && pp) selbstweg_log("Protokoll auf dem USB-Laufwerk: %s", selbstweg_protokoll_setzen(pp, pn) ? "wird ergänzt" : "Pfad abgelehnt");
            }
            if (!auftrag) { auftrag = 1; a_kachel = k; a_start = st; a_m2_bleibt = strstr(puf, "&m2bleibt=1") != NULL;   /* NEU 2.1 (Prüfung 816 P2-1) */
                            neustart = 0; hinweis = 0; weg_seit = 0; unklar_seit = 0; gesehen = 0; auftrag_seit = time(NULL);
                            if (strstr(puf, "&en=1")) SW_EN = 1; else if (strstr(puf, "&en=0")) SW_EN = 0;   /* NEU 1.1: Sprache wie in PS5 Cleanup eingestellt */
                            hinweis_en = SW_EN; }
            /* Prüfung 817 P3-1: "M.2 bleibt" wird eigens bestätigt (ein Startteil bis 2.0 kennt es nicht - dann gilt die Übergabe als nicht bestätigt); bei einem offenen Auftrag
             * kommt es dazu, weggenommen wird es nie */
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-UEBERNOMMEN", JA_M2[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-UEBERNOMMEN-M2BLEIBT";
            if (strstr(puf, "&m2bleibt=1")) { a_m2_bleibt = 1; (void)send(c, JA_M2, sizeof JA_M2 - 1, 0); } else (void)send(c, JA, sizeof JA - 1, 0);
            close(c);
            selbstweg_log("Auftrag übernommen (Kachel %s, Startordner %s) - entfernt wird erst nach dem Ende der Oberfläche", a_kachel ? "ja" : "nein", a_start ? "ja" : "nein");
            continue;
#endif
        }
        if (!strncmp(puf, "GET /ps5cleanup-neustart", 24)) {     /* NEU 1.0.6: "Neu starten" erst nach der Entfernung */
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-NEUSTART-OK";
            static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-KEIN-AUFTRAG";
            if (auftrag) neustart = 1;
            (void)send(c, auftrag ? JA : NEIN, (auftrag ? sizeof JA : sizeof NEIN) - 1, 0); close(c);
            selbstweg_log("Neustart nach der Entfernung: %s", auftrag ? "übernommen" : "abgelehnt (kein Auftrag)");
            continue;
        }
        if (!strncmp(puf, "GET /ps5cleanup-hinweis?", 24)) {     /* NEU 1.0.7: Abbruch mit ○ - Hinweis an die Abschlussmeldung */
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-HINWEIS-OK";
            static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-KEIN-AUFTRAG";
            if (auftrag) { hinweis = strstr(puf, "art=2") ? 2 : 1; hinweis_en = strstr(puf, "en=1") != NULL; }
            (void)send(c, auftrag ? JA : NEIN, (auftrag ? sizeof JA : sizeof NEIN) - 1, 0); close(c);
            selbstweg_log("Hinweis nach Abbruch (%d): %s", hinweis, auftrag ? "übernommen" : "abgelehnt (kein Auftrag)");
            continue;
        }
        /* NEU 1.0.8 (Arbeitsplan 3.2): die Oberfläche bittet, sie zu beenden (statt LoadExec("exit"), das die PS5 als Fehler meldet).
         * Nur, wenn genau diese Oberfläche läuft (Prozess "ps5cleanup_ui" mit der genannten Nummer) und sie die laufende App ist. Erst
         * antworten, dann beenden - sie hat dann schon alles gespeichert und wartet nur noch. */
        if (!strncmp(puf, "GET /ps5cleanup-ichbin?", 23)) {      /* NEU 1.0.10: die Oberfläche fragt, ob diese Prozess-Nummer der Hintergrundteil ist */
            const char *pp = strstr(puf, "pid="); int pid = pp ? atoi(pp + 4) : 0; int ok = pid > 0 && pid == (int)getpid();
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-ICH-BIN-ES";
            static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-ANDERE-NUMMER";
            (void)send(c, ok ? JA : NEIN, (ok ? sizeof JA : sizeof NEIN) - 1, 0); close(c);
            continue;
        }
        if (!strncmp(puf, "GET /ps5cleanup-schliessen?", 27)) {
            const char *pp = strstr(puf, "pid="); int pid = pp ? atoi(pp + 4) : 0;
            pid_t ui = ui_prozess();
            int app = sceSystemServiceGetAppIdOfRunningBigApp();
            /* Codex-Prüfung 75: die laufende App muss genau der Prozess der Oberfläche sein - sonst nichts beenden (die Oberfläche
             * beendet sich dann nach 5 s wie bisher selbst) */
            int von = pid > 0 ? app_von_prozess(pid) : -1;
            int ok = pid > 0 && ui == pid && app > 0 && von == app;
            static const char JA[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-BEENDE-JETZT";
            static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-KEIN-BEENDEN";
            (void)send(c, ok ? JA : NEIN, (ok ? sizeof JA : sizeof NEIN) - 1, 0); close(c);
            if (ok) {
                usleep(300000);
                /* Codex-Prüfung 75: direkt vor dem Beenden nochmal prüfen - läuft inzwischen etwas anderes, nichts tun */
                int app2 = sceSystemServiceGetAppIdOfRunningBigApp();
                if (app2 != app || ui_prozess() != pid || app_von_prozess(pid) != app) {
                    klog_printf("PS5 Cleanup: Beenden abgebrochen - inzwischen läuft eine andere App (0x%x statt 0x%x)\n", app2, app);
                    continue;
                }
                int e = sceSystemServiceKillApp(app, -1, 0, 0);
                int w = 0;
                while (!e && !sceKernelGetAppState(app, 0, 0) && w < 50) { usleep(100000); w++; }
                klog_printf("PS5 Cleanup: Oberfläche beendet (KillApp 0x%08X, nach %d ms %s)\n", (unsigned)e, w * 100, w < 50 ? "weg" : "noch da");
                if (auftrag) selbstweg_log("Oberfläche auf ihren Wunsch beendet (0x%08X)", (unsigned)e);
            } else klog_printf("PS5 Cleanup: Beenden abgelehnt (Prozess %d, Oberfläche %d, laufende App 0x%x, App des Prozesses 0x%x)\n", pid, (int)ui, app, von);
            continue;
        }
#ifdef HG_ELF
        /* NEU 1.4: App mit eigener Kachel - Stand (1.7: ohne "Als App installieren") */
        if (!strncmp(puf, "GET /ps5cleanup-app-status", 26)) {
            char h[32] = ""; int hl = app_helfer(h, sizeof h);
            int ke = app_kachel_eingetragen();   /* NEU 1.4: nur mit eingetragener Kachel gilt die App als da */
            static char a[1200];
            snprintf(a, sizeof a, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nPS5CLEANUP-APP da=%d aktuell=%d helfer=%s modus=%d auftrag=%d ok=%d\n%s",
                     app_ist_da() && ke, app_ist_aktuell() && ke, hl > 0 ? h : "-", app_modus, 0, 0, "");   /* 1.7: kein Installier-Auftrag mehr - Format für die Oberfläche bleibt */
            (void)send(c, a, strlen(a), 0); close(c);
            continue;
        }
#endif
        if (!strncmp(puf, "GET /ps5cleanup-ende", 20)) {  /* neuere Fassung übernimmt */
            if (auftrag) {                                 /* nie mitten in einer Selbstentfernung */
                static const char NEIN[] = "HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\nPS5CLEANUP-ENTFERNT-SICH";
                (void)send(c, NEIN, sizeof NEIN - 1, 0); close(c);
                continue;
            }
            static const char OK[] = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n";
            (void)send(c, OK, sizeof OK - 1, 0);
            close(c); close(s);
            klog_printf("PS5 Cleanup: Hintergrundteil beendet (neuere Fassung übernimmt)\n");
            sceUserServiceTerminate();
            return 0;
        }
        if (strncmp(puf, "GET / ", 6)) {                  /* z. B. favicon.ico: nur antworten, nichts starten */
            static const char NF[] = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            (void)send(c, NF, sizeof NF - 1, 0);
            close(c);
            continue;
        }
        if (auftrag) {                                     /* Kachel während der Selbstentfernung: nichts mehr starten */
            static const char WEG[] =
                "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"
                "<!doctype html><html><head><meta charset=\"utf-8\"><title>PS5 Cleanup</title></head>"
                "<body style=\"background:#0b1020;color:#fff;font:34px sans-serif;text-align:center;padding-top:18%\">"
                "PS5 Cleanup wird entfernt.<br><br><span style=\"font-size:26px;color:#9fb4ff\">Kreis-Taste dr&uuml;cken.<br>"
                "PS5 Cleanup is being removed. Press Circle.</span></body></html>";
            (void)send(c, WEG, sizeof WEG - 1, 0);
            close(c);
            continue;
        }
#ifdef KACHEL_PROBE
        {   /* Druck auf die Kachel kommt über den Browser hier an - mitschreiben, wie es der App gerade geht */
            pid_t ui = ui_prozess(); int app = sceSystemServiceGetAppIdOfRunningBigApp(); char t[160] = "-";
            if (ui > 0) probe_kennung(ui, t, sizeof t);
            probe_zeile("KACHEL gedrückt (Browser-Aufruf 9099): Oberfläche %s (%s), laufende App 0x%x", ui > 0 ? "läuft" : "läuft nicht", t, app);
        }
        if (probe_start_fehler) {   /* der Start unter dieser Kennung klappt nicht - nicht im Kreis neu starten */
            (void)send(c, ANTWORT, sizeof ANTWORT - 1, 0); close(c);
            melde("PS5 Cleanup TEST: Start unter " SO_ID " klappt nicht - Ergebnis steht in kachel_probe.txt.");
            continue;
        }
#endif
        if (ohne_vollbild() && !app_modus) (void)send(c, ANTWORT_14, sizeof ANTWORT_14 - 1, 0);   /* NEU 2.0 (Prüfung 746 P3-2) */
        else (void)send(c, ANTWORT, sizeof ANTWORT - 1, 0);
        close(c);
        if (jetzt - zuletzt < 10) continue;               /* Doppelaufrufe (z. B. favicon) nicht zweimal starten */
        zuletzt = jetzt;
        struct timespec za; clock_gettime(CLOCK_MONOTONIC, &za);
        usleep(500000);
#ifdef HG_ELF
        if (app_modus) {   /* NEU 1.4: im App-Betrieb gibt es keine Web-Kachel mehr - die Oberfläche ist die App */
            melde(SWT("PS5 Cleanup läuft als App - bitte die Kachel PS5 Cleanup benutzen.", "PS5 Cleanup runs as an app - please use the PS5 Cleanup tile."));
            continue;
        }
#endif
        oberflaeche_starten();
#ifdef SIMULATION
        {   /* NEU 1.3 (da_Chris86 19.11.2026: App kommt erst nach etwa 10 s): nur Testfassungen - wohin die Zeit geht */
            struct timespec ze; clock_gettime(CLOCK_MONOTONIC, &ze);
            long ges = (long)(ze.tv_sec - za.tv_sec) * 1000 + (ze.tv_nsec - za.tv_nsec) / 1000000;
            char t[300]; snprintf(t, sizeof t, "Test-Zeiten Kachel: Fenster zu %ld ms, App bereit %ld ms, Programm geladen %ld ms, zusammen %ld ms",
                                  start_hbldr_ms[0], start_hbldr_ms[1], start_hbldr_ms[2], ges);
            melde(t);
        }
#endif
    }
}
