/* PS5 Cleanup 1.4 - Plattform der App mit eigener Kachel (native App PSCL00001, Fassung ANZEIGE)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * NEU 1.4 (da_Chris86 22.11.2026): Die App zeigt und bedient nur den Hintergrund (ps5cleanup.elf, 127.0.0.1:9100). Sie selbst
 * sucht nichts und löscht nichts - der Zugriff ist immer die Simulation (zugriff_sim), Netz, Protokoll-Dateien, Update usw. gibt
 * es hier nicht. Einzige echte Aufgabe: Sonys Löschdienst für Bilder/Videos (geht nur in einer App) - auf Auftrag des Hintergrunds,
 * nur in der echten Fassung (KERN_LOESCHEN). Gegenstück für die Payload-Fassungen: plattform_ps5.c.
 */
#include "../plattform.h"
#include "../../kern/kern.h"
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>

void ps5app_beenden(void);   /* ps5app_sdl.c: zurück zum Startbildschirm */
int sceSystemServiceParamGetInt(int param_id, int *value);
int sceSystemServiceHideSplashScreen(void);
typedef struct { char unused[45]; char message[3075]; } pa_meldung_t;
int sceKernelSendNotificationRequest(int, pa_meldung_t *, size_t, int);
#define SA(de, en) (SP_EN ? (en) : (de))

/* --- Laufzeit-Teile, die der Payload-Baukasten mitbringt, die App aber nicht hat ---
 * __emutls_get_address: Thread-eigene Variablen (_Thread_local im Kern), der Compiler legt sie "emuliert" an (-femulated-tls).
 * Aufbau des Steuerblocks wie in compiler-rt (emutls.c): Größe, Ausrichtung, Nummer, Vorlage. Je Faden eine Tabelle mit den Zeigern. */
typedef struct { size_t groesse, ausrichtung; uintptr_t nummer; void *vorlage; } emutls_steuer;
typedef struct { size_t n; void *z[]; } emutls_tabelle;
static pthread_key_t emutls_schluessel;
static pthread_once_t emutls_einmal = PTHREAD_ONCE_INIT;
static pthread_mutex_t emutls_sperre = PTHREAD_MUTEX_INITIALIZER;
static uintptr_t emutls_anzahl = 0;
static void emutls_weg(void *x)
{
    emutls_tabelle *t = x;
    if (!t) return;
    for (size_t i = 0; i < t->n; i++) if (t->z[i]) free(((void **)t->z[i])[-1]);
    free(t);
}
static void emutls_anlegen(void) { pthread_key_create(&emutls_schluessel, emutls_weg); }
void *__emutls_get_address(emutls_steuer *c)
{
    pthread_once(&emutls_einmal, emutls_anlegen);
    uintptr_t nr = __atomic_load_n(&c->nummer, __ATOMIC_ACQUIRE);
    if (!nr) {
        pthread_mutex_lock(&emutls_sperre);
        nr = c->nummer; if (!nr) { nr = ++emutls_anzahl; __atomic_store_n(&c->nummer, nr, __ATOMIC_RELEASE); }
        pthread_mutex_unlock(&emutls_sperre);
    }
    emutls_tabelle *t = pthread_getspecific(emutls_schluessel);
    if (!t || t->n < nr) {
        size_t n = nr + 16;
        emutls_tabelle *nt = realloc(t, sizeof *nt + n * sizeof(void *));
        if (!nt) abort();
        for (size_t i = t ? nt->n : 0; i < n; i++) nt->z[i] = NULL;
        nt->n = n; t = nt; pthread_setspecific(emutls_schluessel, t);
    }
    if (!t->z[nr - 1]) {
        size_t al = c->ausrichtung < sizeof(void *) ? sizeof(void *) : c->ausrichtung;
        char *roh = malloc(c->groesse + al + sizeof(void *));
        if (!roh) abort();
        uintptr_t a = ((uintptr_t)roh + sizeof(void *) + al - 1) & ~(uintptr_t)(al - 1);
        ((void **)a)[-1] = roh;
        if (c->vorlage) memcpy((void *)a, c->vorlage, c->groesse); else memset((void *)a, 0, c->groesse);
        t->z[nr - 1] = (void *)a;
    }
    return t->z[nr - 1];
}
/* assert() der FreeBSD-Kopfdateien (stb_truetype, stb_image) */
void __assert(const char *funktion, const char *datei, int zeile, const char *ausdruck)
{
    static pa_meldung_t m; memset(&m, 0, sizeof m);
    snprintf(m.message, sizeof m.message, "PS5 Cleanup (App): assert %s - %s:%d (%s)", ausdruck ? ausdruck : "?", datei ? datei : "?", zeile, funktion ? funktion : "?");
    sceKernelSendNotificationRequest(0, &m, sizeof m, 0);
    abort();
}

void plattform_start(void) { sceSystemServiceHideSplashScreen(); }
void plattform_ende(void) { ps5app_beenden(); }
/* NEU 1.9 (.102 19.12.2026 22:50): die App ist ein Titel - während "Wird gesichert/zurückgeholt" meldet sie sich wie ein Videoplayer */
int sceSystemServicePowerTick(void);
void plattform_wach_halten(const char *wer) { (void)wer; sceSystemServicePowerTick(); }
void plattform_konsole(konsole_info *k) { memset(k, 0, sizeof *k); k->ddd = -1; }
bool plattform_englisch(void)
{
    int v = 4;   /* 4 = Deutsch */
    if (sceSystemServiceParamGetInt(1, &v) != 0) return false;
    return v != 4;
}
const char *plattform_sprache_kuerzel(void)   /* NEU 1.4 */
{
    int v = -1;
    if (sceSystemServiceParamGetInt(1, &v) != 0) return "";
    return ps5_sprache_kuerzel(v);
}
const char *plattform_eigener_ort(void) { return ""; }
int plattform_upd_suchorte(const char **o, int max) { (void)o; (void)max; return 0; }
zugriff *plattform_zugriff(void)
{
    datei_optionen o = { .wurzel = "" };
    return zugriff_sim(zugriff_datei(&o));   /* die App löscht nie selbst */
}
const char *plattform_name(void) { return "PS5"; }
bool plattform_neustart(void) { return false; }
bool plattform_neustart_uebergeben(void) { return false; }
bool plattform_hinweis_uebergeben(int art, bool englisch) { (void)art; (void)englisch; return false; }
void plattform_melden(const char *text)
{
    static pa_meldung_t m; memset(&m, 0, sizeof m);
    snprintf(m.message, sizeof m.message, "%s", text ? text : "");
    sceKernelSendNotificationRequest(0, &m, sizeof m, 0);
}
/* Absturz: Benachrichtigung statt stillem Ende (wie plattform_ps5.c, ohne Speicherangaben) */
static const char *am_name = "PS5 Cleanup";
static volatile sig_atomic_t am_schon = 0;
static void am_signal(int sig)
{
    if (am_schon) _exit(1);
    am_schon = 1;
    static pa_meldung_t m;
    memset(&m, 0, sizeof m);
    snprintf(m.message, sizeof m.message, SP_EN ? "%s (app) crashed (signal %d). Please send a photo of this message to the developer (GitHub: PS5-Cleanup)."
                                                : "%s (App) ist abgestürzt (Signal %d). Bitte ein Foto dieser Meldung an den Entwickler schicken (GitHub: PS5-Cleanup).", am_name, sig);
    sceKernelSendNotificationRequest(0, &m, sizeof m, 0);
    _exit(1);
}
void plattform_absturzmelder(const char *name)
{
    am_name = name;
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = am_signal;
    sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL); sigaction(SIGABRT, &sa, NULL);
}
bool plattform_spiele_verdeckt(char *von, size_t n) { if (n) von[0] = 0; return false; }   /* F-126: das prüft der Hintergrund */
bool plattform_speicher(int ort, long long *frei, long long *gesamt) { (void)ort; if (frei) *frei = -1; if (gesamt) *gesamt = -1; return false; }
int plattform_prozessliste(char *aus, size_t max) { if (max) aus[0] = 0; return 0; }
int plattform_fremde_schliessen(char *aus, size_t max, void (*warte)(const char *name, int sek)) { (void)warte; if (max) aus[0] = 0; return 0; }
int plattform_hintergrund(char *aus, size_t max) { if (max) aus[0] = 0; return 0; }
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
/* NEU 1.6 (Fundament): was der Startteil (ELF) beim Start an der Konsole verändert hat - Zeilen mit \n, 0 = nichts oder kein Startteil */
/* NEU 1.6 (da_Chris86 06.12.2026: nach "Update holen" gleich die neue Version): die App gibt die neue ELF aus ihrem Ordner dem ELF-Loader
 * (127.0.0.1:9021) - wie beim App-Start (anzeige.h). Die neue ELF löst den alten Hintergrund ab und erneuert die App-Dateien, sobald die
 * App geschlossen ist. */
bool plattform_elf_starten(const char *daten, size_t n, char *grund, size_t gn)
{
    if (gn) grund[0] = 0;
    if (!daten || n < 1024 || memcmp(daten, "\x7f" "ELF", 4)) { if (gn) snprintf(grund, gn, "keine ELF-Datei"); return false; }
    const char *d = daten;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9021); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    struct timeval zt = { 10, 0 };
    if (s >= 0) setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &zt, sizeof zt);
    if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a) != 0) { int e = errno; if (s >= 0) close(s); if (gn) snprintf(grund, gn, "ELF-Loader (Port 9021) antwortet nicht (%d)", e); return false; }
    size_t w = 0; while (w < n) { ssize_t r = send(s, d + w, n - w, 0); if (r <= 0) break; w += (size_t)r; }
    shutdown(s, SHUT_WR); close(s);
    if (w != n) { if (gn) snprintf(grund, gn, "nur %zu von %zu Byte übergeben", w, n); return false; }
    return true;
}
int plattform_startbericht(char *aus, size_t max)
{
    if (!max) return 0;
    aus[0] = 0;
    int c = socket(AF_INET, SOCK_STREAM, 0);
    if (c < 0) return 0;
    struct timeval z = { 3, 0 };
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &z, sizeof z); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &z, sizeof z);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(9099); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    static const char ANF[] = "GET /ps5cleanup-startbericht HTTP/1.0\r\n\r\n";
    if (connect(c, (struct sockaddr *)&a, sizeof a) || send(c, ANF, sizeof ANF - 1, 0) < 0) { close(c); return 0; }
    char p[4096]; size_t n = 0;
    for (;;) { ssize_t r = recv(c, p + n, sizeof p - 1 - n, 0); if (r <= 0) break; n += (size_t)r; if (n >= sizeof p - 1) break; }
    p[n] = 0; close(c);
    const char *k = strstr(p, "PS5CLEANUP-STARTBERICHT\n");
    if (!k) return 0;   /* älterer Startteil kennt die Frage nicht */
    k += 24;
    snprintf(aus, max, "%s", k);
    int zeilen = 0; for (const char *q = aus; *q; q++) if (*q == '\n') zeilen++;
    return zeilen;
}

void plattform_schliessen_auch(const char *liste) { (void)liste; }
int plattform_usb_kennung(void) { return 0; }
int plattform_usb_anzahl(void) { return 0; }
const char *plattform_protokoll_ordner(int nr) { (void)nr; return NULL; }
long long plattform_frei_bytes(const char *pfad) { (void)pfad; return -1; }
const char *plattform_stick_ordner(void) { return NULL; }
void plattform_protokoll_zeile(const char *t) { (void)t; }
void plattform_protokoll_stick_setzen(const char *pfad) { (void)pfad; }
const char *plattform_test_ordner(void) { return NULL; }
const char *plattform_db_ordner(void) { return NULL; }
void plattform_appinfo_lesen(struct kern *k, void (*zeile)(struct kern *k, const char *titel, const char *feld, const char *wert)) { (void)k; (void)zeile; }
void (*plattform_meldung)(const char *t) = NULL;
bool plattform_neueste_version(const char *eigene, char *tag, size_t n, char *grund, size_t gn)
{ (void)eigene; if (n) tag[0] = 0; snprintf(grund, gn, "%s", SA("in der App nicht", "not in the app")); return false; }
void plattform_neueste_text(char *aus, size_t n) { if (n) aus[0] = 0; }
bool plattform_senden(const char *url, const char *eigene, const char *koerper, size_t len, char *grund, size_t gn)
{ (void)url; (void)eigene; (void)koerper; (void)len; snprintf(grund, gn, "%s", SA("in der App nicht", "not in the app")); return false; }
bool plattform_holen(const char *url, const char *eigene, const char *accept, char **daten, size_t *len, size_t max, char *grund, size_t gn)
{ (void)url; (void)eigene; (void)accept; (void)max; if (daten) *daten = NULL; if (len) *len = 0; snprintf(grund, gn, "%s", SA("in der App nicht", "not in the app")); return false; }
bool plattform_erreichbar(const char *url, const char *eigene, char *grund, size_t gn)
{ (void)url; (void)eigene; snprintf(grund, gn, "%s", SA("in der App nicht", "not in the app")); return false; }
void plattform_name_merken(const char *url) { (void)url; }
int plattform_app_stand(char *aus, size_t n) { (void)aus; (void)n; return -1; }
bool plattform_update_ablegen(const char *ordner, const char *name, const char *daten, size_t len, const char *alt, bool ersetzen,
                             char *ziel, size_t zn, bool *schon_da, bool *alt_geloescht, char *grund, size_t gn)
{
    (void)ordner; (void)name; (void)daten; (void)len; (void)alt; (void)ersetzen;
    if (zn) ziel[0] = 0; if (schon_da) *schon_da = false; if (alt_geloescht) *alt_geloescht = false;
    snprintf(grund, gn, "%s", SA("in der App nicht", "not in the app")); return false;
}

/* --- Bilder und Videos: Sonys Löschdienst (libSceContentDelete) auf Auftrag des Hintergrunds ---
 * Wie plattform_ps5.c (PS5-Test 01.11.2026: sceContentDeleteByPath mit dem Pfad aus Sonys Mediengalerie-Datenbank -> Sony löscht Aufnahme,
 * Begleitdateien und Eintrag). Die App lädt die Bibliothek selbst (sceKernelLoadStartModule) und ruft die Funktionen über feste Importe auf -
 * deren Kennungen (NID) sind genau die aus plattform_ps5.c (zoxb0wEChEM, qC3QW+AltHs). */
#ifdef KERN_LOESCHEN
int sceKernelLoadStartModule(const char *path, size_t args, const void *argp, uint32_t flags, void *opt, int *res);
const char *sceKernelGetFsSandboxRandomWord(void);
/* NEU 1.4 (Codex-Prüfung 543 P1, PS5-Test 26.11.2026: sceKernelDlsym lehnt in der App ab, 0x80020003): wie bei der Tastatur feste Importe -
 * die Kennungen (NID) aus diesen Namen sind genau zoxb0wEChEM und qC3QW+AltHs (plattform_ps5.c). Die Bibliothek beschreibt
 * app/ps5app/stub_contentdelete.c; aufgerufen wird erst, nachdem sceKernelLoadStartModule sie geladen hat (sonst Absturz). */
int sceContentDeleteInitialize(const void *param);
int sceContentDeleteByPath(const char *path);
/* nur direkt aufrufen (Sprungtabelle, wird erst beim ersten Aufruf aufgelöst) - eine genommene Adresse würde schon beim Start der App
 * aufgelöst, wenn die Bibliothek noch nicht geladen ist (dann 0) */
static int cd_init_aufruf(const void *a) { return sceContentDeleteInitialize(a); }
static int cd_pfad_aufruf(const void *a) { return sceContentDeleteByPath((const char *)a); }
typedef struct { uint64_t vorne; uint64_t heap_groesse; uint8_t reserviert[48]; } cd_init_t;
static cd_init_t cd_init;
static void *cd_nach_pfad = NULL;
static int cd_zustand = 0, cd_gestoert = 0;
static char cd_grund_de[200], cd_grund_en[200];
#define cd_grund (SP_EN ? cd_grund_en : cd_grund_de)
typedef struct { int (*f)(const void *); const void *arg; volatile int fertig; volatile int e; } cd_auftrag;
static void *cd_faden(void *x) { cd_auftrag *au = x; au->e = au->f(au->arg); au->fertig = 1; return NULL; }
static int cd_rufe(void *f, const void *arg, int ms, int *e)
{
    if (cd_gestoert) return 0;
    cd_auftrag *au = calloc(1, sizeof *au);
    if (!au) { *e = -1; return 1; }
    au->f = (int (*)(const void *))f; au->arg = arg;
    pthread_t th;
    if (pthread_create(&th, NULL, cd_faden, au)) { free(au); *e = -1; return 1; }
    pthread_detach(th);
    for (int i = 0; i < ms / 10 && !au->fertig; i++) usleep(10000);   /* F-146: bis zur ersten 2.1 100 ms - Sony antwortet nach etwa 70 */
    if (!au->fertig) { cd_gestoert = 1; return 0; }
    *e = au->e; free(au);
    return 1;
}
static bool cd_bereit(void)
{
    if (cd_zustand) return cd_zustand > 0;
    cd_zustand = -1;
    /* NEU 1.4 (PS5-Test 26.11.2026, Tastatur): in der App gibt es "/system/common/lib" nicht (0x80020002) - Sonys Bibliotheken liegen dort
     * unter "/<Zufallswort>/common/lib" (sceKernelGetFsSandboxRandomWord); der alte Pfad bleibt als zweiter Versuch */
    char lp[160]; const char *wort = sceKernelGetFsSandboxRandomWord();
    snprintf(lp, sizeof lp, "/%s/common/lib/libSceContentDelete.sprx", wort ? wort : "system");
    int h = sceKernelLoadStartModule(lp, 0, NULL, 0, NULL, NULL), e = 0;
    if (h < 0) h = sceKernelLoadStartModule("/system/common/lib/libSceContentDelete.sprx", 0, NULL, 0, NULL, NULL);
    void *init = NULL;
    if (h < 0) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos ließ sich nicht laden (0x%08X)", (unsigned)h); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos could not be loaded (0x%08X)", (unsigned)h); return false; }
    init = (void *)cd_init_aufruf; cd_nach_pfad = (void *)cd_pfad_aufruf;
    memset(&cd_init, 0, sizeof cd_init); cd_init.heap_groesse = 0x4000;
    if (!cd_rufe(init, &cd_init, 10000, &e)) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos antwortet nicht (Vorbereitung, 10 s)"); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos does not respond (preparation, 10 s)"); return false; }
    if (e) { snprintf(cd_grund_de, sizeof cd_grund_de, "Sonys Löschdienst für Bilder/Videos lehnt ab (Vorbereitung 0x%08X)", (unsigned)e); snprintf(cd_grund_en, sizeof cd_grund_en, "Sony's delete service for images/videos refuses (preparation 0x%08X)", (unsigned)e); return false; }
    cd_zustand = 1;
    return true;
}
#endif
int plattform_md_ausfuehren(const char *db, char *grund, size_t gn)
{
    if (!db || strncmp(db, "/av_contents/", 13) || strstr(db, "/../")) { snprintf(grund, gn, "%s", SA("kein Pfad der Mediengalerie", "not a Media Gallery path")); return -1; }
#ifdef KERN_LOESCHEN
    if (cd_gestoert) { snprintf(grund, gn, "%s", SA("Sonys Löschdienst hat in dieser Sitzung schon einmal nicht geantwortet", "Sony's delete service already failed to respond once in this session")); return -1; }
    if (!cd_bereit()) { snprintf(grund, gn, "%s", cd_grund); return -1; }
    char *d = strdup(db); if (!d) { snprintf(grund, gn, "%s", SA("kein Speicher", "out of memory")); return -1; }
    int e = 0;
    if (!cd_rufe(cd_nach_pfad, d, 30000, &e)) { snprintf(grund, gn, "%s", SA("Sonys Löschdienst antwortet nicht (30 s)", "Sony's delete service does not respond (30 s)")); return -2; }
    free(d);
    snprintf(grund, gn, "Sony: 0x%08X", (unsigned)e);
    return e;
#else
    snprintf(grund, gn, "%s", SA("diese Fassung löscht nichts", "this version deletes nothing")); return -1;
#endif
}
