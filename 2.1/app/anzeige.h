/* PS5 Cleanup - TV-App im Hintergrundbetrieb
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * anzeige.h - NEU 1.3 (Hintergrundbetrieb, Ziel da_Chris86 18.11.2026 21:37; Plan doku/PLAN_HINTERGRUND_1.3.md): Fassung ANZEIGE.
 * Die TV-App hat keinen Kern. Nachgeschaut und gelöscht wird nur im Hintergrund. Die App holt dieselben Daten wie die Browser-Seite
 * (/zustand mit "tv", /liste) von 127.0.0.1:9100 und zeichnet daraus die Seiten mit denselben Zeichenfunktionen wie bisher (*11). Ihre
 * Tasten schickt sie als Befehl "pad" (gedrückt, gehalten, losgelassen). Kein Bild wird übertragen (Ziel 5: kein Streaming).
 * Wird von app.c eingebunden (Fassung ANZEIGE); alles static.
 */
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
int close(int);   /* unistd.h nicht: app.c hat eine eigene Funktion dup() */
#include <errno.h>

/* ------------------------------------------------------------------ Verbindung zum Hintergrund (HTTP wie der Browser) */
static char az_host[64] = "127.0.0.1"; static int az_port = 9100;
static char az_schl[17];
/* eine Anfrage, ganze Antwort lesen (Connection: close). Gibt den Status zurück (0 = keine Verbindung); *body: malloc, mit 0 am Ende.
 * F-026 (27.12.2026, da_Chris86 17:37 "die Steuerung ist träge am Fernseher"): Kopf und Daten gehen in EINEM Stück hinaus, dazu TCP_NODELAY (hier und
 * in fern.c). Vorher zwei kleine Stücke: das zweite wartet, bis die Gegenseite das erste bestätigt, und die lässt sich damit rund 100 ms Zeit -
 * bei jedem Tastendruck (.43: Mittel 130 ms, höchstens 449 ms; vom PC aus nicht zu sehen, der schickt ein Stück) */
static int az_http(const char *methode, const char *pfad, const char *daten, char **body, size_t *n, int ms)
{
    *body = NULL; if (n) *n = 0;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return 0;
    int eins = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &eins, sizeof eins);
    struct timeval tv = { ms / 1000, (ms % 1000) * 1000 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)az_port);
    if (inet_pton(AF_INET, az_host, &a.sin_addr) != 1) { close(s); return 0; }
    if (connect(s, (struct sockaddr *)&a, sizeof a) != 0) { int e = errno; close(s); return e == ECONNREFUSED ? -1 : 0; }   /* -1: niemand lauscht (Hintergrund beendet) */
    size_t dl = daten ? strlen(daten) : 0;
    char kopf[512], cl[48] = "";   /* ohne Arena: az_http läuft auch in Fäden */
    if (daten) snprintf(cl, sizeof cl, "Content-Length: %zu\r\n", dl);
    int kl = snprintf(kopf, sizeof kopf, "%s %s HTTP/1.1\r\nHost: %s:%d\r\nConnection: close\r\n%s%s\r\n", methode, pfad, az_host, az_port,
                      daten ? "Content-Type: application/json\r\n" : "", cl);
    if (kl <= 0 || (size_t)kl >= sizeof kopf || (size_t)kl + dl > (1u << 20)) { close(s); return 0; }
    char *alles = malloc((size_t)kl + dl); size_t weg = 0, ganz = (size_t)kl + dl;
    if (!alles) { close(s); return 0; }
    memcpy(alles, kopf, (size_t)kl); if (dl) memcpy(alles + kl, daten, dl);
    while (weg < ganz) { ssize_t k = send(s, alles + weg, ganz - weg, 0); if (k <= 0) break; weg += (size_t)k; }
    free(alles);
    if (weg < ganz) { close(s); return 0; }
    size_t cap = 65536, len = 0; char *b = malloc(cap + 1);
    if (!b) { close(s); return 0; }
    for (;;) {
        if (len == cap) { if (cap >= (64u << 20)) break; char *x = realloc(b, cap * 2 + 1); if (!x) break; b = x; cap *= 2; }
        ssize_t k = recv(s, b + len, cap - len, 0);
        if (k <= 0) break;
        len += (size_t)k;
    }
    close(s);
    b[len] = 0;
    int st = 0; if (len > 12 && !strncmp(b, "HTTP/1.", 7)) st = atoi(b + 9);
    char *e = strstr(b, "\r\n\r\n");
    if (!st || !e) { free(b); return 0; }
    e += 4; size_t bn = len - (size_t)(e - b);
    memmove(b, e, bn); b[bn] = 0;
    *body = b; if (n) *n = bn;
    return st;
}
#if defined(PS5_APP) || defined(VORSCHAU)   /* PC-Vorschau (F-041): nur Vorschaubilder von Aufnahmen (AUF/AUB) - ihren Pfad kennt nur der Hintergrund */
/* NEU 1.4: Kachelbild vom Hintergrund holen (wie die Browser-Seite: /bild?id=...). 503 = der Hintergrund lädt es noch - nochmal fragen.
 * Rückgabe: malloc (bild_entpacken gibt es frei), NULL = kein Bild */
static unsigned char *az_bild_holen(const char *id, size_t *n)
{
    for (int v = 0; v < 4; v++) {
        if (!az_schl[0]) { SDL_Delay(300); continue; }
        char p[96], *b = NULL; size_t bn = 0; snprintf(p, sizeof p, "/bild?id=%s&k=%s", id, az_schl);
        int st = az_http("GET", p, NULL, &b, &bn, 6000);
        if (st == 200 && b && bn) { *n = bn; return (unsigned char *)b; }
        free(b);
        if (st != 503) return NULL;
    }
    return NULL;
}
#endif
#ifdef PS5_APP
/* NEU 1.4: ein Versuch (für den Bilder-Faden in app.c, kb_faden) - 200 mit Daten, sonst der Status; ohne Schlüssel 503 (später nochmal) */
static int az_http_bild(const char *id, unsigned char **d, size_t *n)
{
    *d = NULL; *n = 0;
    if (!az_schl[0]) return 503;
    char p[96], *b = NULL; size_t bn = 0; snprintf(p, sizeof p, "/bild?id=%s&k=%s", id, az_schl);
    int st = az_http("GET", p, NULL, &b, &bn, 6000);
    if (st == 200 && b && bn) { *d = (unsigned char *)b; *n = bn; return 200; }
    free(b);
    return st == 200 ? 404 : st;   /* 200 ohne Daten: es gibt keins */
}
#endif
#if defined(PS5_APP) && defined(GPU)
/* NEU 2.0 (Effekt 2, da_Chris86 23.12.2026: "Spiel-Hintergrundbild wie auf der PS5-Startseite"): hat der Eintrag im Kasten ein Bild, holt ein
 * eigener Faden das große Bild des Spiels/der App vom Hintergrund (/hgbild, Sonys pic0) - das Zeichnen wartet nie. Der Grafikchip blendet weich
 * über (gpu_zeichnen.c gz_kunst_*). Bis das neue Bild da ist, bleibt das alte stehen; gibt es keins, kommt das eigene Hintergrundbild zurück. */
static pthread_mutex_t ak_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t ak_c = PTHREAD_COND_INITIALIZER;
static char ak_auftrag[16], ak_gefragt[16], ak_dieses[16]; static bool ak_gesetzt, ak_faden_an;
static struct { char id[16]; unsigned char *d; size_t n; int w, h, st; } ak_post;   /* st: 0 leer, 1 Bild, 2 keins */
static char ak_keins[64][10]; static int ak_keins_n;
static struct { char id[16]; unsigned char *d; int w, h; } ak_lade;   /* NEU 2.0 (27.12.2026): wird gerade in Streifen hochgeladen (d != NULL) */
static char ak_wunsch[16]; static Uint32 ak_wunsch_seit;               /* markiertes Spiel, dessen Bild noch zu holen ist, und seit wann es markiert ist */
#define AK_RUHE 150                                                    /* erst holen, wenn die Markierung so lange steht (ms) - beim Durchblättern sonst 8 MB je Taste */
#include "spielbild.h"   /* ak_bc7_halb, ak_entpacken - alles aus gross_holen, zurück nur mit gross_frei (F-020) */
static void *ak_faden(void *x)
{
    (void)x;
    for (;;) {
        char id[16];
        pthread_mutex_lock(&ak_m); while (!ak_auftrag[0]) pthread_cond_wait(&ak_c, &ak_m); memcpy(id, ak_auftrag, sizeof id); ak_auftrag[0] = 0; pthread_mutex_unlock(&ak_m);
        char *b = NULL; size_t bn = 0; int st = 0;
        for (int v = 0; v < 3; v++) {
            if (!az_schl[0]) { SDL_Delay(300); continue; }
            char p[96]; snprintf(p, sizeof p, "/hgbild?id=%s&k=%s", id, az_schl);
            st = az_http("GET", p, NULL, &b, &bn, 8000);
            if (st == 200 || st == 404 || st == 400) break;
            free(b); b = NULL; SDL_Delay(400);
        }
        unsigned char *d = NULL; size_t n = 0; int w = 0, h = 0, erg = st == 200 || st == 404 || st == 400 ? 2 : 0;   /* 0: keine Antwort - später nochmal */
        if (st == 200 && b && bn > 148) { d = ak_entpacken((const unsigned char *)b, bn, &n, &w, &h); if (d) erg = 1; }
        free(b);
        pthread_mutex_lock(&ak_m);
        if (ak_post.st == 1) gross_frei(ak_post.d);   /* F-020: Bilder von ak_entpacken nie mit free() */
        snprintf(ak_post.id, sizeof ak_post.id, "%s", id); ak_post.d = d; ak_post.n = n; ak_post.w = w; ak_post.h = h; ak_post.st = erg;
        if (!erg) ak_gefragt[0] = 0;
        pthread_mutex_unlock(&ak_m);
        neu_zeichnen();
    }
    return NULL;
}
static bool ak_ist_keins(const char *id) { for (int i = 0; i < ak_keins_n && i < 64; i++) if (!strcmp(ak_keins[i], id)) return true; return false; }
static void ak_setzen(const char *id)   /* im Bild: dieses Spielbild soll zu sehen sein (NULL = keins) */
{
    ak_gesetzt = true; ak_dieses[0] = 0;
    if (!id || strlen(id) < 9) return;
    for (int i = 0; i < 4; i++) if (id[i] < 'A' || id[i] > 'Z') return;
    for (int i = 4; i < 9; i++) if (id[i] < '0' || id[i] > '9') return;
    if (!strncmp(id, "PLD", 3) || !strncmp(id, "ELF", 3)) return;
    memcpy(ak_dieses, id, 9); ak_dieses[9] = 0;
}
static void ak_anfang(void)   /* vor dem Zeichnen: angekommenes Bild auf den Grafikchip */
{
    ak_gesetzt = false;
    pthread_mutex_lock(&ak_m);
    int st = ak_post.st; char id[16]; memcpy(id, ak_post.id, sizeof id); unsigned char *d = ak_post.d; size_t n = ak_post.n; int w = ak_post.w, h = ak_post.h;
    ak_post.st = 0; ak_post.d = NULL;
    pthread_mutex_unlock(&ak_m);
    if (st == 1 && w > 0 && h > 0 && n >= (size_t)w * h * 4) {   /* NEU 2.0 (27.12.2026): fertige Bildpunkte in Streifen, siehe unten */
        gross_frei(ak_lade.d); ak_lade.d = NULL;
        if (gz_kunst_anfangen(id, w, h)) { ak_lade.d = d; d = NULL; memcpy(ak_lade.id, id, sizeof ak_lade.id); ak_lade.w = w; ak_lade.h = h; st = 0; }
        else { st = 2; plattform_protokoll_zeile(gz_fehler()); }
    } else if (st == 1) {
        Uint32 t0 = SDL_GetTicks(); bool ok = gz_kunst_neu(id, d, n, w, h); Uint32 dt = SDL_GetTicks() - t0;
        if (dt >= 20) { char z[96]; snprintf(z, sizeof z, "Zeit TV-App: Spielbild %s hochgeladen in %u ms (%dx%d)", id, (unsigned)dt, w, h); plattform_protokoll_zeile(z); }   /* Selbstprüfung 27.12.2026 */
        if (!ok) { st = 2; plattform_protokoll_zeile(gz_fehler()); }
    }
    if (st == 1 || st == 2) gross_frei(d);
    if (st == 2 && !ak_ist_keins(id)) snprintf(ak_keins[ak_keins_n++ % 64], 10, "%s", id);
    if (ak_lade.d) {
        int r = gz_kunst_weiter(ak_lade.d, 3.f);
        if (r) { gross_frei(ak_lade.d); ak_lade.d = NULL; if (r < 0 && !ak_ist_keins(ak_lade.id)) { plattform_protokoll_zeile(gz_fehler()); snprintf(ak_keins[ak_keins_n++ % 64], 10, "%s", ak_lade.id); } }
    }
}
static void ak_ende(void)   /* nach dem Zeichnen: zeigen, anfragen, weiter überblenden */
{
    const char *id = ak_gesetzt && ak_dieses[0] ? ak_dieses : NULL;
    if (ak_lade.d && (!id || strcmp(id, ak_lade.id))) {   /* schon weitergegangen: den Rest nicht mehr hochladen */
        gz_kunst_abbrechen(); gross_frei(ak_lade.d); ak_lade.d = NULL;
        pthread_mutex_lock(&ak_m); if (!strcmp(ak_gefragt, ak_lade.id)) ak_gefragt[0] = 0; pthread_mutex_unlock(&ak_m);
    }
    if (!id || strcmp(id, ak_wunsch)) ak_wunsch[0] = 0;
    if (!id || ak_ist_keins(id)) gz_kunst_zeigen(NULL);
    else if (gz_kunst_da(id)) gz_kunst_zeigen(id);
    else if (strcmp(ak_gefragt, id) && !ak_wunsch[0]) { snprintf(ak_wunsch, sizeof ak_wunsch, "%s", id); ak_wunsch_seit = SDL_GetTicks(); }   /* geholt wird in ak_holen */
    if (gz_kunst_bewegt() || ak_lade.d) neu_zeichnen();
}
static void ak_holen(void)   /* aus der Hauptschleife: steht die Markierung still, das Bild des Spiels anfordern - der jüngste Wunsch ersetzt einen noch nicht abgeholten */
{
    if (!ak_wunsch[0] || SDL_GetTicks() - ak_wunsch_seit < AK_RUHE) return;
    pthread_mutex_lock(&ak_m);
    if (!ak_faden_an) { pthread_t t; if (pthread_create(&t, NULL, ak_faden, NULL) == 0) { pthread_detach(t); ak_faden_an = true; } }
    snprintf(ak_auftrag, sizeof ak_auftrag, "%s", ak_wunsch); snprintf(ak_gefragt, sizeof ak_gefragt, "%s", ak_wunsch);
    pthread_cond_signal(&ak_c);
    pthread_mutex_unlock(&ak_m);
    ak_wunsch[0] = 0;
}
#endif
/* NEU 1.4-2.0 (da_Chris86 25.11.2026: "Kachel antippen, und alles läuft"): die App bringt die ELF mit (im eigenen Ordner, in der App
 * /app0) und startet sie selbst - sie schickt die Datei an den ELF-Loader des Jailbreaks (127.0.0.1:9021), genau wie der Payload
 * Manager. Kein eigener Rechte-Helfer: die Rechte hat der ELF-Loader, die ELF arbeitet wie bisher. Nur einmal je App-Start und nur,
 * wenn auf 9100 nachweislich niemand lauscht (Verbindung abgewiesen) und die App noch nie verbunden war. Klappt es nicht, bleibt der
 * bisherige Hinweis "bitte ELF starten". Die ELF selbst erkennt die App und startet dann nur den Hintergrund (start/ps5cleanup.c). */
#ifdef PS5_APP
#include <dirent.h>
#include <strings.h>
#define AZ_APP_ORT "/app0"
#define AZ_LADER_PORT 9021
#define AZ_ELF_MAX (128u << 20)
enum { AZ_SS_NOCH_NICHT = 0, AZ_SS_GESCHICKT, AZ_SS_KEINE_ELF, AZ_SS_KEIN_LADER, AZ_SS_FEHLER };
static volatile int az_selbststart = AZ_SS_NOCH_NICHT;
static volatile Uint32 az_selbststart_zeit;
/* die mitgebrachte ELF: ps5cleanup*.elf im App-Ordner (nach einem Update kann sie ps5cleanup_v<neu>.elf heißen). Gelesen wird mit
 * open/read (der Laufzeit-Ersatz der App ist keine volle C-Bibliothek - fopen gilt dort nicht als sicher). */
#include <fcntl.h>
ssize_t read(int, void *, size_t);
off_t lseek(int, off_t, int);
static char az_ss_info[480];   /* 1.9 (Prüfung 719): 160 schnitt Russisch/Arabisch ab */   /* was beim Selbststart passiert ist - steht klein unter dem Hinweis, falls er nicht klappt */
static bool az_eigene_elf(char *p, size_t pn)
{
    DIR *d = opendir(AZ_APP_ORT);
    if (d) {
        struct dirent *e; bool ok = false;
        while (!ok && (e = readdir(d)) != NULL) {
            const char *n = e->d_name; size_t l = strlen(n);
            if (l < 14 || strncasecmp(n, "ps5cleanup", 10) || strcasecmp(n + l - 4, ".elf")) continue;
            if (snprintf(p, pn, "%s/%s", AZ_APP_ORT, n) >= (int)pn) continue;
            /* stat, nicht lstat: in der App ist lstat auf /app0 nicht erlaubt (PS5-Test 25.11.2026: Fehler 1). Eine fremde Datei schützt
             * die Prüfung der Kennung beim Senden */
            struct stat s; ok = stat(p, &s) == 0 && S_ISREG(s.st_mode) && s.st_size > 64 && (unsigned long long)s.st_size <= AZ_ELF_MAX;
        }
        closedir(d);
        if (ok) { snprintf(az_ss_info, sizeof az_ss_info, TP("ELF aus %s", "ELF from %s"), p); return true; }   /* NEU 2.0 (Punkt 9 a): fürs Protokoll */
        snprintf(az_ss_info, sizeof az_ss_info, TP("%s: keine ps5cleanup*.elf", "%s: no ps5cleanup*.elf"), AZ_APP_ORT);
    } else snprintf(az_ss_info, sizeof az_ss_info, TP("%s nicht lesbar (%d)", "%s not readable (%d)"), AZ_APP_ORT, errno);
    /* ohne Ordnerliste: die Namen, unter denen sie liegt */
    static const char *const N[] = { AZ_APP_ORT "/ps5cleanup.elf", AZ_APP_ORT "/ps5cleanup_v" VERSION_NUMMER ".elf" };   /* fester Name in der App (app_zip.py, Update, app_elf_nachlegen) */
    for (size_t i = 0; i < sizeof N / sizeof N[0]; i++) {
        struct stat s;
        if (stat(N[i], &s) == 0 && S_ISREG(s.st_mode) && s.st_size > 64 && (unsigned long long)s.st_size <= AZ_ELF_MAX) {
            snprintf(p, pn, "%s", N[i]); { size_t l = strlen(az_ss_info); snprintf(az_ss_info + l, sizeof az_ss_info - l, TP("; ELF aus %s", "; ELF from %s"), p); } return true; }
    }
    /* NEU 2.0 (Arbeitsplan Punkt 9 a, Original-.24 FW 14.42 25.12.2026: "/app0 nicht lesbar (1)" - opendir und stat auf /app0 verweigert): der
     * Ordner, aus dem ShadowMount+ die App einträgt (/data/homebrew/PSCL00001, App-ZIP und ProsperoStore legen sie dorthin). Die Prüfung der
     * Kennung beim Senden bleibt - geschickt wird nur PS5 Cleanup selbst. */
    static const char *const D[] = { "/data/homebrew/PSCL00001/ps5cleanup.elf", "/user/data/homebrew/PSCL00001/ps5cleanup.elf",
                                     "/data/homebrew/PSCL00001/ps5cleanup_v" VERSION_NUMMER ".elf" };
    int fe = 0;
    for (size_t i = 0; i < sizeof D / sizeof D[0]; i++) {
        struct stat s;
        int r = stat(D[i], &s);
        if (r == 0 && S_ISREG(s.st_mode) && s.st_size > 64 && (unsigned long long)s.st_size <= AZ_ELF_MAX) {
            snprintf(p, pn, "%s", D[i]); { size_t l = strlen(az_ss_info); snprintf(az_ss_info + l, sizeof az_ss_info - l, TP("; ELF aus %s", "; ELF from %s"), p); } return true; }
        if (!fe) fe = r != 0 ? errno : -1;   /* Prüfung 744 P3-4: -1 = Datei da, aber keine passende ELF */
    }
    { size_t l = strlen(az_ss_info); snprintf(az_ss_info + l, sizeof az_ss_info - l, ", /data/homebrew/PSCL00001: %d", fe); }
    return false;
}
static int az_elf_schicken(void)
{
    /* NEU 1.8 (PS5-Test .102 13.12.2026 13:14): als Oberfläche der ELF (Startordner PSCL00002) liegt keine ELF im App-Ordner - nach
     * "Beenden" öffnete die Kachel nur "PS5 Cleanup nicht gestartet". Die ELF wartet aber weiter auf 127.0.0.1:9099 (wie bis 1.7 der Druck
     * auf ihre Kachel): dort anklopfen - sie startet den Hintergrund und holt die Oberfläche nach vorn (start/ps5cleanup.c). */
    if (!strcmp(kennz11(), "ELF")) {
        int s = socket(AF_INET, SOCK_STREAM, 0);
        if (s < 0) { snprintf(az_ss_info, sizeof az_ss_info, TP("kein Netz (%d)", "no network (%d)"), errno); return AZ_SS_FEHLER; }
        struct timeval tv = { 3, 0 };
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9099);
        inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
        if (connect(s, (struct sockaddr *)&a, sizeof a) != 0) {
            snprintf(az_ss_info, sizeof az_ss_info, T("ELF läuft nicht (9099: %d)", "ELF not running (9099: %d)"), errno); close(s); return AZ_SS_KEINE_ELF;
        }
        static const char G[] = "GET / HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n";
        bool ok = send(s, G, sizeof G - 1, 0) == (ssize_t)(sizeof G - 1);
        char r[64]; if (ok) (void)recv(s, r, sizeof r, 0);
        close(s);
        snprintf(az_ss_info, sizeof az_ss_info, "ELF 9099: %s", ok ? "ok" : TP("nicht gesendet", "not sent"));
        return ok ? AZ_SS_GESCHICKT : AZ_SS_FEHLER;
    }
    /* PS5-Test 25.11.2026: die App bekommt nur wenig Speicher am Stück (16 MB ließen sich nicht anfordern) - deshalb nicht die ganze
     * Datei laden, sondern in Stücken lesen und gleich weiterschicken */
    char p[300];
    if (!az_eigene_elf(p, sizeof p)) return AZ_SS_KEINE_ELF;
    /* NEU 2.0 (Punkt 9 a, Test .102 25.12.2026 12:56): die Herkunft (inkl. Fehlernummer von /app0) merken - die Meldung nach dem Senden
     * überschrieb sie, im Protokoll stand nur "… Byte an 9021" */
    char herkunft[300]; snprintf(herkunft, sizeof herkunft, "%s", az_ss_info);
    int fd = open(p, O_RDONLY);
    if (fd < 0) { snprintf(az_ss_info, sizeof az_ss_info, TP("ELF nicht lesbar (%d)", "ELF not readable (%d)"), errno); return AZ_SS_KEINE_ELF; }
    struct stat st; size_t n = fstat(fd, &st) == 0 ? (size_t)st.st_size : 0;
    enum { STUECK = 256 * 1024 };
    unsigned char *b = malloc(STUECK);
    if (!b) { close(fd); snprintf(az_ss_info, sizeof az_ss_info, "%s", TP("kein Speicher", "out of memory")); return AZ_SS_FEHLER; }
    ssize_t k0 = read(fd, b, STUECK);
    if (k0 < 64 || memcmp(b, "\x7f" "ELF", 4) || n < 64 || n > AZ_ELF_MAX) {   /* nur eine echte ELF wird geschickt */
        snprintf(az_ss_info, sizeof az_ss_info, TP("%zu Byte, keine ELF", "%zu bytes, not an ELF"), n); free(b); close(fd); return AZ_SS_KEINE_ELF;
    }
    {   /* Codex-Prüfung 538: nur PS5 Cleanup selbst - die Datei muss unsere Kennung tragen (wie "Update holen", app/upd_suche.c) */
        size_t kl = strlen(KERN_KENNUNG), rest = 0; bool gefunden = false; ssize_t k = k0;
        unsigned char *c = malloc(STUECK + kl);
        if (!c) { free(b); close(fd); snprintf(az_ss_info, sizeof az_ss_info, "%s", TP("kein Speicher", "out of memory")); return AZ_SS_FEHLER; }
        while (!gefunden && k > 0) {
            memcpy(c + rest, b, (size_t)k); size_t m = rest + (size_t)k;
            for (size_t i = 0; !gefunden && i + kl <= m; i++) if (c[i] == (unsigned char)KERN_KENNUNG[0] && !memcmp(c + i, KERN_KENNUNG, kl)) gefunden = true;
            rest = m < kl - 1 ? m : kl - 1; memmove(c, c + m - rest, rest);   /* das Ende behalten - die Kennung kann über eine Stückgrenze gehen */
            if (!gefunden) k = read(fd, b, STUECK);
        }
        free(c);
        if (!gefunden || lseek(fd, 0, SEEK_SET) != 0 || (k0 = read(fd, b, STUECK)) < 64) {
            snprintf(az_ss_info, sizeof az_ss_info, "%s", TP("ELF ohne Kennung von PS5 Cleanup", "ELF without the ID of PS5 Cleanup")); free(b); close(fd); return AZ_SS_KEINE_ELF;
        }
    }
    {   /* NEU 1.5 (Codex-Prüfung 589, Arbeitsplan Punkt 7): nie eine ÄLTERE ELF zu dieser App schicken - sonst liefe die neue App mit einem
         * alten Hintergrund (z. B. wenn die neue Version nur über den ELF-Loader kam und keine Datei auf der PS5 liegt). Dann der Hinweis,
         * die neue .elf einmal zu starten - sie legt sich selbst in die App. */
        enum { UEB = 48 }; char v[32] = ""; size_t rest = 0; ssize_t k = k0;
        unsigned char *c = malloc(STUECK + UEB);
        if (!c) { free(b); close(fd); snprintf(az_ss_info, sizeof az_ss_info, "%s", TP("kein Speicher", "out of memory")); return AZ_SS_FEHLER; }
        while (!v[0] && k > 0) {
            memcpy(c + rest, b, (size_t)k); size_t m = rest + (size_t)k;
            version_aus_daten((const char *)c, m, v, sizeof v);
            rest = m < UEB ? m : UEB; memmove(c, c + m - rest, rest);
            if (!v[0]) k = read(fd, b, STUECK);
        }
        free(c);
        if (version_vgl(v, VERSION_NUMMER) < 0) {
            /* Prüfung 632: übers Netz geschickt kommt die ELF nicht in die App - sie muss einmal als Datei auf der Konsole liegen */
            snprintf(az_ss_info, sizeof az_ss_info, T("ELF in der App ist älter (%s) als die App (%s): neue ELF einmal aus dem Hauptordner des USB-Sticks starten",
                                                      "ELF in the app is older (%s) than the app (%s): start the new ELF once from the main folder of the USB stick"), v[0] ? v : "1.4", VERSION_NUMMER);
            free(b); close(fd); return AZ_SS_KEINE_ELF;
        }
        if (lseek(fd, 0, SEEK_SET) != 0 || (k0 = read(fd, b, STUECK)) < 64) { snprintf(az_ss_info, sizeof az_ss_info, "%s", TP("ELF nicht lesbar", "ELF not readable")); free(b); close(fd); return AZ_SS_KEINE_ELF; }
    }
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { snprintf(az_ss_info, sizeof az_ss_info, TP("kein Netz (%d)", "no network (%d)"), errno); free(b); close(fd); return AZ_SS_KEIN_LADER; }
    struct timeval tv = { 5, 0 };
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(AZ_LADER_PORT);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (connect(s, (struct sockaddr *)&a, sizeof a) != 0) { snprintf(az_ss_info, sizeof az_ss_info, "ELF-Loader 9021: %d", errno); close(s); free(b); close(fd); return AZ_SS_KEIN_LADER; }
    size_t w = 0; ssize_t k = k0; bool ok = true;
    while (ok && k > 0) {
        for (ssize_t o = 0; o < k; ) { ssize_t g = send(s, b + o, (size_t)(k - o), 0); if (g <= 0) { ok = false; break; } o += g; w += (size_t)g; }
        if (ok) { k = read(fd, b, STUECK); if (k < 0) ok = false; }
    }
    close(s); close(fd); free(b);
    snprintf(az_ss_info, sizeof az_ss_info, TP("%zu von %zu Byte an 9021 (%s)", "%zu of %zu bytes to 9021 (%s)"), w, n, herkunft);
    return ok && w == n ? AZ_SS_GESCHICKT : AZ_SS_FEHLER;
}
#endif
static int az_schluessel_st;   /* Status des letzten Versuchs (-1 = niemand lauscht) - nur im Faden */
static bool az_schluessel_holen(void)   /* wie die Browser-Seite: steht in "/" (meta name="k") */
{
    char *b = NULL; int st = az_http("GET", "/", NULL, &b, NULL, 3000); az_schluessel_st = st;
    bool ok = false;
    if (st == 200 && b) {
        const char *p = strstr(b, "name=\"k\" content=\"");
        if (p) { p += 18; size_t l = strcspn(p, "\""); if (l == 16) { memcpy(az_schl, p, 16); az_schl[16] = 0; ok = true; } }
    }
    free(b);
    return ok;
}

/* ------------------------------------------------------------------ Daten: ein Faden holt, der Hauptfaden zeichnet */
static pthread_mutex_t az_m = PTHREAD_MUTEX_INITIALIZER;
static char *az_roh_zustand, *az_roh_liste;   /* zuletzt geholt (unter az_m), vom Hauptfaden übernommen */
static bool az_verbunden;                      /* unter az_m */
/* NEU 2.0 (Prüfung 771 P2-1): jeder Befehl geht mit dem Schlüssel des Hintergrunds ab, dessen Stand die TV-App gerade ZEIGT. Startet der Hintergrund neu (neuer
 * Schlüssel), weist der neue alles ab, was noch zur alten Seite gehört - vorher galt ein Druck auf die alte Seite mit ihren alten Nummern im neuen Hintergrund */
static char az_roh_schl[17], az_schl_stand[17];   /* unter az_m: Schlüssel zu az_roh_zustand / zu dem, was AZ zeigt */
static unsigned long az_v;                     /* Nummer des letzten Zustands */
static cJSON *AZ, *AZ_LISTE;                   /* nur im Hauptfaden */
static Uint32 az_arbeit_seit;                  /* aus "ar.ms" - die Uhr läuft in der TV-App weiter */
static Uint32 az_kurz_bis;                     /* eigene kurze Meldung der TV-App (sonst kommt sie vom Hintergrund) */
static Uint32 az_x_seit;                       /* ✕ wird gehalten seit (aus "xh" des Hintergrunds, hier weitergezählt) */
static volatile bool az_laeuft = true;
static volatile Uint32 az_verlust_seit;      /* NEU 1.4: seit wann die Verbindung weg ist (0 = verbunden) */
static bool az_deinst_ende;                    /* NEU 1.4: Deinstallieren geglückt - endet der Hintergrund, schließt die App sofort */
static volatile bool az_war_da;                /* war schon einmal mit dem Hintergrund verbunden */
static volatile Uint32 az_weg_seit;            /* seit wann niemand mehr auf dem Port lauscht (0 = lauscht) */
static Uint32 az_start_zeit;
static void az_lauscht(int st) { if (st == -1) { if (!az_weg_seit) az_weg_seit = SDL_GetTicks() ? SDL_GetTicks() : 1; } else if (st > 0) { az_weg_seit = 0; az_war_da = true; } }
#ifdef PS5_APP
/* NEU 1.4-2.0 (Codex-Prüfung 539): ist 9100 belegt, weicht PS5 Cleanup auf 9101..9109 aus - dort mitsuchen, auch wenn auf 9100 ein
 * fremder Dienst antwortet. Gefunden: az_port zeigt dorthin. Nicht gefunden: az_port wie vorher, az_schluessel_st wie auf dem alten Port */
static bool az_schluessel_suchen(void)
{
    if (az_schluessel_holen()) return true;
    if (getenv("PS5C_HINTERGRUND_ADRESSE")) return false;   /* fest eingestellte Adresse (PC-Vorschau) - nicht woanders suchen */
    int alt = az_port, st = az_schluessel_st;
    for (int pt = 9100; pt <= 9109; pt++) { if (pt == alt) continue; az_port = pt; if (az_schluessel_holen()) return true; }
    az_port = alt; az_schluessel_st = st;
    return false;
}
#else
#define az_schluessel_suchen az_schluessel_holen
#endif
static double az_d(const cJSON *o, const char *k, double d); static const cJSON *az_o(const cJSON *o, const char *k);   /* stehen weiter unten */
#define AZ_PROT_MAX 3000
static char *az_prot[AZ_PROT_MAX]; static int az_prot_n;   /* Protokollzeilen (unter az_m) - wie G.log im Hintergrund, über /protokoll geholt */
static long long az_prot_bis;                              /* so viele Zeilen hat der Hintergrund bisher geschrieben, die TV-App hat sie */
static void az_prot_holen(long long pn)   /* im Faden: neue Zeilen nachholen (je Abruf höchstens 500) */
{
    for (int runde = 0; runde < 8 && az_prot_bis < pn; runde++) {
        char q[96], *b = NULL; snprintf(q, sizeof q, "/protokoll?ab=%lld&k=%s", az_prot_bis, az_schl);
        if (az_http("GET", q, NULL, &b, NULL, 5000) != 200 || !b) { free(b); return; }
        cJSON *j = cJSON_Parse(b); free(b);
        if (!j) return;
        long long ab = (long long)az_d(j, "ab", 0), bis = (long long)az_d(j, "bis", 0); const cJSON *z;
        pthread_mutex_lock(&az_m);
        if (ab > az_prot_bis) { for (int i = 0; i < az_prot_n; i++) free(az_prot[i]); az_prot_n = 0; }   /* Lücke (Ringpuffer übergelaufen) */
        cJSON_ArrayForEach(z, az_o(j, "z")) {
            if (az_prot_n == AZ_PROT_MAX) { free(az_prot[0]); memmove(az_prot, az_prot + 1, sizeof az_prot[0] * (AZ_PROT_MAX - 1)); az_prot_n--; }
            az_prot[az_prot_n++] = strdup(cJSON_IsString(z) ? z->valuestring : "");
        }
        az_prot_bis = bis > az_prot_bis ? bis : az_prot_bis;
        pthread_mutex_unlock(&az_m);
        cJSON_Delete(j);
        if (bis <= ab) return;
    }
}
static unsigned az_stand_nr;   /* NEU 1.8 (Gesamttest 11.12.2026): Zähler der angekommenen Stände - die PC-Vorschau wartet darauf (az_skript_schritt) */
static uint64_t az_zm_taste, az_zm_stand;   /* NEU 1.3: Zeitmessung (ZM) - wann zuletzt eine Taste gedrückt bzw. ein neuer Stand angekommen ist */
static void *az_faden(void *x)
{
    (void)x;
    int liste_v = -2; Uint32 zuletzt_ok = 0;
    while (az_laeuft) {
#ifdef PS5_APP
        if (!az_schl[0] && !az_war_da && az_selbststart == AZ_SS_NOCH_NICHT) {   /* NEU 1.4-2.0: einmal nachsehen - läuft die ELF schon? */
            /* Codex-Prüfung 538-540: läuft PS5 Cleanup schon (9100 oder ein Port bis 9109), dorthin verbinden statt die ELF ein zweites
             * Mal zu schicken. Geschickt wird nur, wenn auf 9100 niemand lauscht: ist 9100 von einem anderen Programm belegt, startet die
             * ELF ohnehin nicht (start/ps5cleanup.c meldet das) - dann bleibt es beim Hinweis; wird 9100 frei, startet die App sie noch */
            if (az_schluessel_suchen()) az_selbststart = AZ_SS_FEHLER + 1;   /* lief schon - nichts zu starten */
            else if (az_schluessel_st == -1) { az_selbststart = az_elf_schicken(); az_selbststart_zeit = SDL_GetTicks() ? SDL_GetTicks() : 1; neu_zeichnen(); }
            else if (az_schluessel_st > 0) snprintf(az_ss_info, sizeof az_ss_info, "%s", TP("Port 9100 von einem anderen Programm belegt", "port 9100 is used by another program"));
        }
#endif
        /* Codex-Prüfung 539/540: eine Antwort ohne unseren Schlüssel (fremder Dienst) zählt nicht als "war schon verbunden" */
        if (!az_schl[0] && !az_schluessel_suchen()) { az_lauscht(az_schluessel_st > 0 ? -1 : az_schluessel_st); pthread_mutex_lock(&az_m); az_verbunden = false; pthread_mutex_unlock(&az_m); neu_zeichnen(); SDL_Delay(500); continue; }
        char kk[17]; snprintf(kk, sizeof kk, "%s", az_schl);
        char p[96], *b = NULL; snprintf(p, sizeof p, "/zustand?v=%lu&k=%s", az_v, kk);
        int st = az_http("GET", p, NULL, &b, NULL, 10000);
        az_lauscht(st);
        if (st == 403) {   /* neuer Schlüssel (Hintergrund neu gestartet): nichts vom alten gilt weiter - sein Stand kommt sofort (v=0), Liste und Protokoll von vorn */
            az_schl[0] = 0; liste_v = -2; az_v = 0; free(b);
            pthread_mutex_lock(&az_m); for (int i = 0; i < az_prot_n; i++) free(az_prot[i]); az_prot_n = 0; az_prot_bis = 0; pthread_mutex_unlock(&az_m);
            continue;
        }
        if (st != 200 && st != 204) { free(b); pthread_mutex_lock(&az_m); if (az_verbunden || !az_verlust_seit) az_verlust_seit = SDL_GetTicks() | 1; az_verbunden = false; pthread_mutex_unlock(&az_m); neu_zeichnen(); SDL_Delay(300); continue; }
        zuletzt_ok = SDL_GetTicks(); (void)zuletzt_ok;
        if (st == 200 && b) { uint64_t t = mess_ms(), ta = __atomic_load_n(&az_zm_taste, __ATOMIC_ACQUIRE); if (ta) ZM("ZEIT tv: Taste bis neuer Stand %llu ms\n", (unsigned long long)(t - ta)); __atomic_store_n(&az_zm_stand, t, __ATOMIC_RELEASE); }
        if (st == 204 || !b) { free(b); continue; }                           /* nichts Neues */
        cJSON *j = cJSON_Parse(b);
        int lv = -1;
        long long pn = -1;
        if (j) { const cJSON *v = cJSON_GetObjectItem(j, "v"); if (cJSON_IsNumber(v)) az_v = (unsigned long)v->valuedouble; const cJSON *l = cJSON_GetObjectItem(j, "lv"); if (cJSON_IsNumber(l)) lv = (int)l->valuedouble;
                 const cJSON *p = cJSON_GetObjectItem(j, "pn"); if (cJSON_IsNumber(p)) pn = (long long)p->valuedouble; cJSON_Delete(j); }
        if (pn >= 0 && pn < az_prot_bis) { pthread_mutex_lock(&az_m); for (int i = 0; i < az_prot_n; i++) free(az_prot[i]); az_prot_n = 0; az_prot_bis = 0; pthread_mutex_unlock(&az_m); }   /* Hintergrund neu gestartet */
        if (pn > az_prot_bis) az_prot_holen(pn);
        char *lb = NULL;
        if (lv >= 0 && lv != liste_v) {
            char q[64]; snprintf(q, sizeof q, "/liste?k=%s", az_schl);
            if (az_http("GET", q, NULL, &lb, NULL, 10000) == 200 && lb) liste_v = lv; else { free(lb); lb = NULL; }
        }
        pthread_mutex_lock(&az_m);
        free(az_roh_zustand); az_roh_zustand = b; memcpy(az_roh_schl, kk, sizeof kk); az_verbunden = true; az_verlust_seit = 0; az_stand_nr++;
        if (lb) { free(az_roh_liste); az_roh_liste = lb; }
        pthread_mutex_unlock(&az_m);
        neu_zeichnen();
    }
    return NULL;
}
static uint64_t az_bz_n, az_bz_summe, az_bz_max;   /* F-026: wie lange ein Befehl an den Hintergrund unterwegs ist (samt Antwort) - alle 10 s ins Protokoll */
static void az_schl_fuer_befehl(char k[17]) { pthread_mutex_lock(&az_m); snprintf(k, 17, "%s", az_schl_stand[0] ? az_schl_stand : az_schl); pthread_mutex_unlock(&az_m); }
static void az_befehl_mit(const char *json, const char *schl)   /* wie der Browser: POST /befehl - wartet auf die Antwort */
{
    if (!schl[0]) return;
    char p[64], *b = NULL; snprintf(p, sizeof p, "/befehl?k=%s", schl);
    uint64_t a = mess_ms(), d;
    az_http("POST", p, json, &b, NULL, 3000);
    free(b);
    d = mess_ms() - a; __atomic_fetch_add(&az_bz_n, 1, __ATOMIC_RELAXED); __atomic_fetch_add(&az_bz_summe, d, __ATOMIC_RELAXED);
    if (d > __atomic_load_n(&az_bz_max, __ATOMIC_RELAXED)) __atomic_store_n(&az_bz_max, d, __ATOMIC_RELAXED);
}
static void az_befehl_sofort(const char *json) { char k[17]; az_schl_fuer_befehl(k); az_befehl_mit(json, k); }
/* NEU 1.4 (da_Chris86 23.11.2026: "dauert eine halbe Sekunde, bis er umschwenkt"): jeder Tastendruck wurde bisher in der Hauptschleife
 * abgeschickt und auf die Antwort gewartet - so lange stand das Zeichnen. Jetzt schickt ein eigener Faden die Befehle der Reihe nach ab;
 * die Hauptschleife reiht sie nur ein. */
#define AZ_SENDE_MAX 128
static char *az_sende[AZ_SENDE_MAX], az_sende_k[AZ_SENDE_MAX][17]; static int az_sende_a, az_sende_n; static bool az_sende_an;
static bool az_sende_laufend; static unsigned az_gesendet;   /* NEU 1.8: für die PC-Vorschau - Befehl unterwegs / Zahl der Befehle */
static pthread_mutex_t az_sende_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t az_sende_c = PTHREAD_COND_INITIALIZER;
static void *az_sende_faden(void *x)
{
    (void)x;
    for (;;) {
        pthread_mutex_lock(&az_sende_m);
        while (!az_sende_n) pthread_cond_wait(&az_sende_c, &az_sende_m);
        char *j = az_sende[az_sende_a], sk[17]; memcpy(sk, az_sende_k[az_sende_a], sizeof sk); az_sende_a = (az_sende_a + 1) % AZ_SENDE_MAX; az_sende_n--; az_sende_laufend = true;
        pthread_mutex_unlock(&az_sende_m);
        az_befehl_mit(j, sk); free(j);
        pthread_mutex_lock(&az_sende_m); az_sende_laufend = false; pthread_mutex_unlock(&az_sende_m);
    }
    return NULL;
}
static void az_befehl(const char *json)
{
    if (!az_schl[0] || !json) return;
    az_gesendet++;
    char *k = strdup(json), sk[17]; az_schl_fuer_befehl(sk);   /* der Schlüssel zählt jetzt, nicht erst beim Abschicken */
    pthread_mutex_lock(&az_sende_m);
    if (!az_sende_an) { pthread_t t; if (pthread_create(&t, NULL, az_sende_faden, NULL) == 0) { pthread_detach(t); az_sende_an = true; } }
    bool rein = k && az_sende_an && az_sende_n < AZ_SENDE_MAX;
    if (rein) { const int q = (az_sende_a + az_sende_n) % AZ_SENDE_MAX; az_sende[q] = k; memcpy(az_sende_k[q], sk, sizeof sk); az_sende_n++; pthread_cond_signal(&az_sende_c); }
    pthread_mutex_unlock(&az_sende_m);
    if (!rein) { free(k); az_befehl_mit(json, sk); }   /* kein Faden oder Schlange voll: wie bisher direkt */
}
static const char *az_s(const cJSON *o, const char *k) { const cJSON *x = o ? cJSON_GetObjectItem(o, k) : NULL; return cJSON_IsString(x) ? x->valuestring : ""; }
static int az_n(const cJSON *o, const char *k, int d) { const cJSON *x = o ? cJSON_GetObjectItem(o, k) : NULL; return cJSON_IsNumber(x) ? (int)x->valuedouble : d; }
static double az_d(const cJSON *o, const char *k, double d) { const cJSON *x = o ? cJSON_GetObjectItem(o, k) : NULL; return cJSON_IsNumber(x) ? x->valuedouble : d; }
static bool az_b(const cJSON *o, const char *k) { const cJSON *x = o ? cJSON_GetObjectItem(o, k) : NULL; return cJSON_IsTrue(x); }
static const cJSON *az_o(const cJSON *o, const char *k) { return o ? cJSON_GetObjectItem(o, k) : NULL; }
static bool az_ist(const char *a, const char *b) { return a && b && !strcmp(a, b); }
static bool az_fremd(void) { return AZ && !az_ist(az_s(AZ, "fassung"), FASSUNG_ART); }   /* Codex-Prüfung 372: andere Art von Fassung im Hintergrund */
static const float *az_sym(const char *n)
{
    static const struct { const char *n; const float *s; } S[] = {
        { "KONSOLE", SYM_KONSOLE }, { "SCHILD_HAKEN", SYM_SCHILD_HAKEN }, { "SCHEIBE", SYM_SCHEIBE }, { "LAEDT", SYM_LAEDT },
        { "JAILBREAK", SYM_JAILBREAK }, { "WARNUNG", SYM_WARNUNG }, { "INFO", SYM_INFO }, { "SCHLOSS", SYM_SCHLOSS } };
    for (size_t i = 0; i < sizeof S / sizeof S[0]; i++) if (az_ist(n, S[i].n)) return S[i].s;
    return SYM_INFO;
}
/* neue Daten übernehmen und die einfachen Werte spiegeln, damit die bisherigen Bausteine (Fußleiste, Kopf, Versions-Pille, kurze
 * Meldung, ○-Balken) unverändert zeichnen */
static bool az_uebernehmen(void)
{
    pthread_mutex_lock(&az_m);
    char *z = az_roh_zustand, *l = az_roh_liste; az_roh_zustand = NULL; az_roh_liste = NULL;
    char zs[17] = ""; if (z) memcpy(zs, az_roh_schl, sizeof zs);
    pthread_mutex_unlock(&az_m);
    bool neu = false, gilt = false;   /* gilt: der neue Stand ließ sich lesen (Prüfung 772 P3-1) - erst dann gehen Befehle mit seinem Schlüssel ab */
    /* NEU 1.4 (23.11.2026, Messung am PC: die App zeichnete auch ohne Änderung rund 90 Bilder pro Sekunde): kommt genau derselbe Stand
     * noch einmal, wird nicht neu gezeichnet - das spart auf der PS5 die meiste Rechenzeit */
    static char *z_alt, *l_alt;
    if (z && z_alt && !strcmp(z, z_alt)) { free(z); z = NULL; gilt = true; }
    if (l && l_alt && !strcmp(l, l_alt)) { free(l); l = NULL; }
    if (z) { cJSON *j = cJSON_Parse(z); if (j) { cJSON_Delete(AZ); AZ = j; neu = gilt = true; free(z_alt); z_alt = z; } else free(z); }
    if (gilt) { pthread_mutex_lock(&az_m); memcpy(az_schl_stand, zs, sizeof az_schl_stand); pthread_mutex_unlock(&az_m); }
    if (l) { cJSON *j = cJSON_Parse(l); if (j) { cJSON_Delete(AZ_LISTE); AZ_LISTE = j; neu = true; free(l_alt); l_alt = l; } else free(l); }
    if (!AZ) return neu;
    { const char *sp = az_s(AZ, "sprache"); sp_setzen(sp && *sp ? sp_aus_kuerzel(sp) : SP_DE); }   /* NEU 1.5: auch es/pt */
    testmodus = az_b(AZ, "testmodus");
    pthread_mutex_lock(&upd_m); snprintf(upd_neu, sizeof upd_neu, "%s", az_s(AZ, "update"));
    {   /* NEU 1.7: die Punkte "Neu in x" kommen schon in der eingestellten Sprache - für beide Sprachen merken */
        int n = 0; const cJSON *pe; cJSON_ArrayForEach(pe, az_o(AZ, "update_p")) if (n < UPD_PUNKTE && cJSON_IsString(pe)) {
            snprintf(upd_p_de[n], UPD_NEU_LAENGE, "%s", pe->valuestring); snprintf(upd_p_en[n], UPD_NEU_LAENGE, "%s", pe->valuestring); n++; }
        upd_pn_de = upd_pn_en = n; upd_en_saetze = az_b(AZ, "update_s");
    }
    pthread_mutex_unlock(&upd_m);
    { const cJSON *k = az_o(AZ, "karte"); karte_uebernehmen(k, k ? az_s(k, "sp") : "", k && az_b(k, "upd")); }   /* NEU 1.8: Live-Kästchen vom Hintergrund */
    const cJSON *h = az_o(AZ, "hinweis");
    if (h) { snprintf(hinweis_kurz, sizeof hinweis_kurz, "%s", az_s(h, "t")); hinweis_bis = SDL_GetTicks() + 60000; if (!hinweis_bis) hinweis_bis = 1; }
    else if (!(az_kurz_bis && (Sint32)(az_kurz_bis - SDL_GetTicks()) > 0)) hinweis_bis = 0;   /* eigene Meldung der TV-App bleibt */
    const cJSON *tv = az_o(AZ, "tv");
    /* 1.4 (da_Chris86 25.11.2026: der Balken beim Halten lief nicht flüssig): einmal mit dem Hintergrund abgleichen, danach läuft die eigene Uhr
     * weiter - jeder neue Stand setzte den Anfang sonst um die Laufzeit der Nachricht zurück, der Balken ruckte. Neu nur bei mehr als 250 ms Abweichung. */
    { int kh = az_n(tv, "kh", -1);
      if (kh < 0) kreis_seit = 0;
      else { Uint32 neu = SDL_GetTicks() - (Uint32)kh; if (!neu) neu = 1; if (!kreis_seit || abs((Sint32)(neu - kreis_seit)) > 250) kreis_seit = neu; } }
    { int xh = az_n(tv, "xh", -1);
      if (xh < 0) az_x_seit = 0;
      else { Uint32 neu = SDL_GetTicks() - (Uint32)xh * HALTEN_MS / 1000; if (!neu) neu = 1; if (!az_x_seit || abs((Sint32)(neu - az_x_seit)) > 250) az_x_seit = neu; } }
    G.dlg_nr = az_n(az_o(AZ, "frage"), "nr", 0);                              /* Laufschrift der Hinweise beginnt bei jeder Frage neu */
    { int ms = az_n(az_o(tv, "ar"), "ms", -1); az_arbeit_seit = ms >= 0 ? SDL_GetTicks() - (Uint32)ms : 0; if (ms >= 0 && !az_arbeit_seit) az_arbeit_seit = 1; }
    G.beschaeftigt = az_b(tv, "besch");                                       /* fuss11: kein ○-Balken, solange gearbeitet wird */
    return neu;
}

/* ------------------------------------------------------------------ Startseite (schirm_start11 aus den Daten) */
static void az_optionen(const cJSON *tv);   /* steht weiter unten */
static void az_sicherung(const cJSON *tv);   /* NEU 1.9, steht weiter unten */
static int az_opt_lokal = -1; static Uint32 az_opt_zeit;   /* NEU 1.8: eigene Markierung im Optionsmenü (az_opt_bewegen) */
static void az_start_oben(const cJSON *tv)
{
    int y = R11_O, h = 300, bw = 960;
    stil11_laden();
    leuchten(R11_X, y, bw, h, 24, 40, S_TUERKIS, .14f);
    if (b11_banner_b.px) bild11_zeichnen(&b11_banner_b, R11_X, y, bw, h, 24); else karte11(R11_X, y, bw, h, 24);
    { flaeche r = { false, V1(0, 0), 0x1E4A73, 1, 1, 1, 0, 0 }; flaeche_zeichnen(R11_X, y, bw, h, 24, &r); }
    int cx = R11_X + bw + 24, cw = BREITE - R11_X - cx, chh = (h - 32) / 3, i = 0;
    const cJSON *z;
    cJSON_ArrayForEach(z, az_o(tv, "chips")) {
        if (i >= 3) break;
        int b = az_n(z, "b", -1);
        chip11(cx, y + i * (chh + 16), cw, chh, az_n(z, "a", 0), az_sym(az_s(z, "sym")), b >= 0 && b < 6 ? &b11_kon[b] : NULL, az_s(z, "t"), az_s(z, "u"));
        i++;
    }
}
static void az_wusstest(const cJSON *tv, int x, int y, int w)   /* wie wusstest11 - Wert und Satz vom Hintergrund */
{
    const cJSON *ww = az_o(tv, "wusstest");
    const char *wert = az_s(ww, "w"), *satz = az_s(ww, "s");
    flaeche f = { false, V1(0xFFFFFF, .045f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, 60, 14, &f);
    symbol(SYM_INFO, x + 18, y + 16, 28, S_GRAU2);
    int tx = x + 18 + 28 + 14;
    text(tx, y + 38, 1, 22, S_TEXT_W, wert); tx += textbreite(1, 22, wert) + 8;
    text_passend(tx, y + 38, 0, 22, 17, S_TEXT2, satz, x + w - 18 - tx);
}
static void az_start_suche(const cJSON *tv, int y, int h)   /* wie start_suche11 */
{
    const cJSON *s = az_o(tv, "suche");
    bool ab = az_b(s, "ab");
    int pz = (int)(weich(2, az_n(s, "pz", 0)) + .5);   /* NEU 1.4 (da_Chris86 25.11.2026: "switcht von 23 % auf 70 %"): weich nachlaufen wie die ELF */
    int lw = 560, rx = R11_X + lw + 24, rw = BREITE - R11_X - rx;
    karte11(R11_X, y, lw, h, 20);
    {
        zeilen z = umbrechen(1, 30, ab ? T("Wird abgebrochen …", "Cancelling …")
                                       : az_b(s, "lw_w") ? T("Ein Laufwerk war kurz weg – ich warte darauf", "A drive was briefly gone – waiting for it")   /* Prüfung 719 (716 P3-1) */
                                       : T("Ich schaue nach, was auf deiner PS5 liegt", "Looking at what is on your PS5"), lw - 64);
        for (int i = 0; i < z.n && i < 2; i++) text_mitte(R11_X + lw / 2, y + 32 + 34 + i * 38, 1, 30, S_TEXT_W, z.z[i]);
    }
    float cx = R11_X + lw / 2.f, cy = y + 32 + 76 + 30 + 135;
    leuchten((int)cx - 135, (int)cy - 135, 270, 270, 135, 40, S_TUERKIS, .2f);
    kreis(cx, cy, 135, 0x2A3644);
    if (pz > 0) ring_teil(cx, cy, 126, 18, pz / 100.f, S_TUERKIS);
    kreis(cx, cy, 117, 0x161E28);
    text_mitte((int)cx, (int)cy + 20, 3, 72, S_TEXT_W, a_fmt(fa, "%d %%", pz));
    suche_rest11_text((int)cx, (int)cy + 62, az_s(s, "rest"));
    {
        int gh = 96, gy = y + h - 32 - gh;
        gruen11(R11_X + 32, gy, lw - 64, gh, 14);
        symbol(SYM_SCHILD_HAKEN, R11_X + 32 + 20, gy + gh / 2 - 14, 28, S_GRUEN);
        zeilen z = umbrechen(0, 26, T("Es wird nur nachgeschaut – nichts wird verändert.", "Only looking – nothing is changed."), lw - 64 - 20 - 28 - 16 - 16);
        for (int i = 0; i < z.n && i < 2; i++) text(R11_X + 32 + 20 + 28 + 16, gy + gh / 2 - (z.n - 1) * 17 + 9 + i * 34, 0, 26, S_TEXT, z.z[i]);
    }
    karte11(rx, y, rw, h, 20);
    text_gesperrt(rx + 28, y + 28 + 24, 1, 24, S_GRAU2, T("LAUFWERKE", "DRIVES"), .14f);
    int ly = y + 28 + 24 + 20;
    const cJSON *d; int di = 0;
    cJSON_ArrayForEach(d, az_o(s, "lw")) {
        int zu = az_n(d, "zu", 0); float an = (float)az_d(d, "an", 0);
        an = (float)(weich(3 + (di < 4 ? di : 3), (an > 1.f ? 1.f : an) * 100.0) / 100.0); di++;   /* NEU 1.4: der Balken gleitet statt zu springen */
        int rh = 82;
        if (zu == 1) fokus11(rx + 28, ly, rw - 56, rh, 14, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(rx + 28, ly, rw - 56, rh, 14, &f); }
        const char *nm = az_s(d, "n");
        text(rx + 28 + 20, ly + 40, 1, 28, S_TEXT_W, nm);
        text(rx + 28 + 20 + textbreite(1, 28, nm) + 16, ly + 40, 0, 24, S_GRAU, az_s(d, "g"));
        const char *st = zu == 2 ? T("fertig", "done") : zu == 1 ? T("läuft …", "running …") : T("wartet", "waiting");
        text_rechts(rx + rw - 28 - 20, ly + 40, 1, 26, zu == 2 ? S_GRUEN : zu == 1 ? S_TUERKIS : S_GRAU, st);
        int bx = rx + 28 + 20, bw = rw - 56 - 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx, ly + 58, bw, 10, 5, &sb); }
        if (an > 0) rund(bx, ly + 58, (int)(bw * an) < 10 ? 10 : (int)(bw * an), 10, 5, S_TUERKIS);
        ly += rh + 8;
    }
    az_wusstest(tv, rx + 28, ly + 6, rw - 56);
    {
        int n = az_n(s, "gef", 0), by = y + h - 36;
        if (az_b(s, "pruef")) text(rx + 28, by, 0, 28, S_TEXT2, T("Zuerst die Sicherheitsprüfung: was geschützt bleiben muss …", "First the safety check: what must stay protected …"));
        else {
            const char *t1 = T("Bisher gefunden:", "Found so far:"), *t2 = a_fmt(fa, "%d", (int)(weich(7, n) + .5)), *t3 = az_s(s, "eintr");   /* 1.4: zählt hoch */
            int x = rx + 28; text(x, by, 0, 28, S_TEXT2, t1); x += textbreite(0, 28, t1) + 16;
            text(x, by + 4, 3, 40, S_TEXT_W, t2); x += textbreite(3, 40, t2); text(x, by, 3, 28, S_TEXT_W, t3); x += textbreite(3, 28, t3) + 24;
            const char *gz = az_s(s, "gz"); if (gz[0]) text_rechts(rx + rw - 28, by, 0, 26, S_GRAU, kuerzen(0, 26, gz, rx + rw - 28 - x));   /* F-048 */
        }
    }
}
static void az_start_nachher(const cJSON *tv, int y, int h)   /* wie start_nachher11 */
{
    const cJSON *x = az_o(tv, "nachher");
    karte11(R11_X, y, BREITE - 2 * R11_X, h, 20);
    int tx = R11_X + 32, ty = y + 28;
    text(tx, ty + 30, 1, 30, S_TEXT_W, T("Das liegt auf deiner PS5", "This is on your PS5"));
    const char *gross = az_s(x, "gross");
    {   /* 1.9 (21.12.2026): wie seiten_11.h - nicht in "wird noch gezählt" hineinlaufen */
        int zx = tx + textbreite(1, 30, T("Das liegt auf deiner PS5", "This is on your PS5")) + 20;
        int zb = BREITE - R11_X - 32 - textbreite(3, 52, gross) - 24 - (az_b(x, "zaehlt") ? textbreite(0, 24, T("wird noch gezählt …", "still counting …")) + 24 : 0) - zx;
        if (zb > 900) zb = 900; if (zb < 120) zb = 120;
        text_passend(zx, ty + 30, 0, 24, 18, S_GRAU, az_s(x, "zusatz"), zb);
    }
    text_rechts(BREITE - R11_X - 32, ty + 36, 3, 52, S_TEXT_W, gross);
    if (az_b(x, "zaehlt")) text_rechts(BREITE - R11_X - 32 - textbreite(3, 52, gross) - 16, ty + 36, 0, 24, S_GRAU, T("wird noch gezählt …", "still counting …"));
    /* NEU 2.0 (Neuentwurf 26.12.2026, wie start_nachher11): die drei Reiter Spiele / Medien / Weiteres statt der 7 Bereiche - Name, Symbol,
     * Größe und Anzahl schickt der Hintergrund (nachher.k: k, n, g, z) */
    int nk = cJSON_GetArraySize(az_o(x, "k")); if (nk < 1) nk = 1;
    int ky = ty + 60 + 16, kh = y + h - 24 - ky, gap = 24, kw = (BREITE - 2 * R11_X - 64 - (nk - 1) * gap) / nk, ki = 0;
    const cJSON *z;
    cJSON_ArrayForEach(z, az_o(x, "k")) { bereichskachel11_n(tx + ki * (kw + gap), ky, kw, kh, az_n(z, "k", 0), az_s(z, "n"), az_s(z, "g"), az_s(z, "z")); ki++; }
}
static void az_schirm_start(const cJSON *tv)
{
    hintergrund11();
    const char *s = az_s(tv, "s");
    bool suche = az_ist(s, "suche"), nachher = az_ist(s, "nachher");
    az_start_oben(tv);
    int y = R11_O + 300 + 24;
    if (!nachher) {
        int h = FUSS11_Y - 24 - y;
        if (suche) az_start_suche(tv, y, h); else start_vorher11(y, h);
        fussknopf kn[5]; int n = 0;
        if (suche) { if (az_b(az_o(tv, "suche"), "abbr") && !az_b(az_o(tv, "suche"), "ab")) kn[n++] = (fussknopf){ KN_O, T("Abbrechen", "Cancel"), false }; }
        else {
            kn[n++] = (fussknopf){ KN_X, T("Nachschauen", "Scan"), false };
            kn[n++] = (fussknopf){ KN_QUADRAT, sp_name((SP_SPRACHE + 1) % SP_ANZAHL), false };
            kn[n++] = (fussknopf){ KN_OPT, T("Optionen", "Options"), false };
            kn[n++] = (fussknopf){ KN_O, T("halten: Beenden", "hold: Quit"), false };
            kn[n++] = (fussknopf){ KN_TOUCH, T("Backup", "Backup"), false };   /* NEU 1.9 */
        }
        fuss11(kn, n, NULL);
    } else {
        int wh = 150, wy = FUSS11_Y - 24 - wh, h = wy - 24 - y;
        az_start_nachher(tv, y, h);
        int ww = (BREITE - 2 * R11_X - 24) / 2;
        weg11(R11_X, wy, ww, wh, true, KN_X, T("Selbst auswählen", "Choose yourself"), T("Du hakst an, was weg soll. Nichts ist vorher angehakt.", "You tick what should go. Nothing is ticked beforehand."));
        weg11(R11_X + ww + 24, wy, ww, wh, false, KN_DREIECK, T("Alles bereinigen", "Clean up everything"), T("Löscht alles auf der internen SSD, auch deine Spiele – wie frisch eingerichtet, ohne Reset.", "Deletes everything on the internal SSD, including your games – like freshly set up, without a reset."));
        fussknopf kn[5] = { { KN_QUADRAT, sp_name((SP_SPRACHE + 1) % SP_ANZAHL), false }, { KN_R1, T("Nochmal nachschauen", "Scan again"), false },
                            { KN_O, T("halten: Beenden", "hold: Quit"), false }, { KN_TOUCH, T("Backup", "Backup"), false }, { KN_OPT, T("Optionen", "Options"), false } };
        const char *a = az_s(AZ, "adresse");
        fuss11(kn, 5, a[0] ? (strncmp(a, "http://", 7) ? a : a + 7) : NULL);
    }
    if (az_b(tv, "opt")) az_optionen(tv); else az_opt_lokal = -1;
}

/* ------------------------------------------------------------------ Auswahl-Liste (schirm_liste aus den Daten) */
static int az_al_py = 0;                               /* Bildlauf - nur hier in der TV-App */
static int az_lf_fb = 0, az_lf_ab = 0, az_lf_at = -1, az_lf_fg = -2, az_lf_lv = -2;   static bool az_lf_an = false;   /* NEU 1.4: lokale Markierung der TV-App, von az_schirm_liste gelesen */
static const cJSON *az_bereich(int k) { const cJSON *b; cJSON_ArrayForEach(b, az_o(AZ_LISTE, "bereiche")) if (az_n(b, "k", -1) == k) return b; return NULL; }
static const cJSON *az_e(int i) { const cJSON *e = az_o(AZ_LISTE, "e"); return i >= 0 && cJSON_IsArray(e) ? cJSON_GetArrayItem(e, i) : NULL; }
static bool az_wahl(int i) { const char *w = az_s(AZ, "wahl"); return i >= 0 && (size_t)i < strlen(w) && w[i] == '1'; }
static bool az_gesperrt(int i) { const char *s = az_s(AZ, "sperr"); if (s[0]) return i >= 0 && (size_t)i < strlen(s) && s[i] == '1'; return az_b(az_e(i), "x"); }
static const char *az_sperrgrund(int i) { const char *g = az_s(az_o(AZ, "sperr_g"), a_fmt(fa, "%d", i)); return g[0] ? g : az_s(az_e(i), "xg"); }
static int az_t_e(const cJSON *t) { return az_n(t, "e", -1); }
static int az_block_zustand(const cJSON *bl)   /* al_zustand */
{
    int w = 0, m = 0; const cJSON *t;
    cJSON_ArrayForEach(t, az_o(bl, "t")) { int e = az_t_e(t); if (!az_e(e) || az_gesperrt(e)) continue; m++; if (az_wahl(e)) w++; }
    return w == 0 ? 0 : w == m ? 2 : 1;
}
static const char *az_block_warnung(const cJSON *bl, bool *jb)   /* al_warnung */
{
    *jb = false;
    if (az_n(bl, "kopf", -1) < 0) return NULL;
    int rw = 0, n = cJSON_GetArraySize(az_o(bl, "t")); const cJSON *t;
    cJSON_ArrayForEach(t, az_o(bl, "t")) { int e = az_t_e(t); const cJSON *x = az_e(e); if (x && az_wahl(e) && az_ist(az_s(x, "a"), "r")) { rw++; if (az_b(x, "j")) *jb = true; } }
    if (!rw) return NULL;
    if (*jb) return T("Danach startet dein Jailbreak über diesen Weg nicht mehr. Du brauchst einen anderen Einstieg.", "Afterwards your jailbreak no longer starts this way. You need another entry point.");
    {   /* NEU 2.0 (B12): alles Rote davon ist gesichert ("gs" = Zeit der Sicherung) */
        const char *gd = NULL; bool alle = true;
        cJSON_ArrayForEach(t, az_o(bl, "t")) { int e = az_t_e(t); const cJSON *x = az_e(e); if (!x || !az_wahl(e) || !az_ist(az_s(x, "a"), "r")) continue; const char *g = az_s(x, "gs"); if (!g || !g[0]) alle = false; else if (!gd) gd = g; }
        if (alle && gd) return a_fmt(fa, T("Gesichert am %s – mit „Backup“ zurückholbar.", "Backed up on %s – can be restored with \"Backup\"."), gd);
    }
    if (n > 1) return rw == 1 ? T("1 Teil davon ist danach endgültig weg.", "1 part of it is gone for good afterwards.")
                              : a_fmt(fa, T("%d Teile davon sind danach endgültig weg.", "%d parts of it are gone for good afterwards."), rw);
    return T("Danach endgültig weg – das lässt sich nicht zurückholen.", "Gone for good afterwards – this cannot be brought back.");
}
static const char *az_ort_lang(const char *o) { return o && o[0] ? o : T("Intern", "Internal"); }
static eintrag *az_bild_e(const char *id)   /* Kachelbild über die Kennung (bild_kennung nimmt KachelId) */
{
    if (!id || !id[0]) return NULL;
    eintrag *f = a_hole(fa, sizeof *f); memset(f, 0, sizeof *f); f->KachelId = a_kopie(fa, id);
    return f;
}
static const void *az_wer(int k, int e) { return (const void *)(intptr_t)(1 + k * 1000000 + e); }   /* nur zum Wiedererkennen (Laufschrift) */
static void az_kopf_zeile(int ox, int ow, int ry, const cJSON *bl, int k, bool fok)   /* al_kopf_zeile */
{
    bool reste = az_n(bl, "kopf", -1) < 0; const cJSON *ts = az_o(bl, "t"); int nt = cJSON_GetArraySize(ts);
    bool einzeln = nt == 1 && !reste;
    int f0i = nt > 0 ? az_t_e(cJSON_GetArrayItem(ts, 0)) : -1; const cJSON *f0 = az_e(f0i);
    bool gesp = einzeln && az_gesperrt(f0i);
    bool wjb; const char *warn = az_block_warnung(bl, &wjb);
    int h = AL_KOPF + (warn ? AL_WARN : 0), cy = ry + AL_KOPF / 2;
    if (warn) {
        uint32_t wf = wjb ? S_GOLD : N_ROT;
        flaeche fl = { false, V1(wjb ? 0x1A1608 : 0x200C0C, .9f), wf, 1, 1, 2, 0, 0 };
        leuchten(ox, ry, ow, h, 14, 16, wf, .2f); flaeche_zeichnen(ox, ry, ow, h, 14, &fl);
    } else if (fok) fokus11(ox, ry, ow, AL_KOPF, 14, 2);
    if (warn && fok) { flaeche r = { false, V1(0, 0), S_BLAU_H, 1, 1, 3, 0, 0 }; flaeche_zeichnen(ox - 2, ry - 2, ow + 4, h + 4, 16, &r); }
    haken42(ox + 16, cy - 21, einzeln ? (az_wahl(f0i) ? 2 : 0) : az_block_zustand(bl), gesp, k == 7 || (einzeln && az_b(f0, "j")));
    const char *nm0 = einzeln ? az_s(f0, "n") : az_s(bl, "name");
    bild_kachel11(ox + 74, ry + 5, 76, 17, reste ? NULL : az_bild_e(einzeln ? az_s(f0, "i") : az_s(bl, "i")), k, nm0, gesp ? .55f : 1.f);
    int nx = ox + 74 + 76 + 16, xr = ox + ow - 16;
    const char *gr = gesp ? "–" : einzeln ? az_s(f0, "g") : az_s(bl, "g");
    text_rechts(xr, cy + 10, 1, 26, S_TEXT_W, gr);
    const char *ok = "";
    if (!reste) {
        if (einzeln) ok = az_ort_lang(az_s(f0, "o"));
        else {
            const char *orte[4] = { T("Intern", "Internal"), "M.2", T("Erweiterter Speicher", "Extended storage"), "USB" }; bool da[4] = { 0 }; const cJSON *t;
            cJSON_ArrayForEach(t, ts) { const char *o = az_ort_lang(az_s(az_e(az_t_e(t)), "o")); for (int i = 0; i < 4; i++) if (!strcmp(o, orte[i])) da[i] = true; }
            for (int i = 0; i < 4; i++) if (da[i]) ok = ok[0] ? VERB(fa, ok, " + ", orte[i]) : orte[i];
        }
    }
    int gw = textbreite(1, 26, gr); if (gw < 116) gw = 116;
    int okx = xr - gw - 16; ort_kaestchen(okx, cy, ok);
    int rechts = okx - ort_kaestchen_breite(ok) - 16;
    const char *name = nm0, *was = einzeln ? az_s(f0, "w") : a_fmt(fa, az_b(bl, "ok") ? T("%d Teile · ohne Kachel", "%d parts · no tile") : T("%d Teile", "%d parts"), nt);
    const char *folge = reste ? T("nichts geht verloren", "nothing is lost") : einzeln ? az_s(f0, "s") : az_s(bl, "s");
    const char *g = gesp ? az_sperrgrund(f0i) : "";
    const char *unter = gesp && g[0] ? gesperrt_text(g)
                      : was[0] && folge[0] && strcmp(was, folge) ? VERB(fa, was, " · ", folge) : was[0] ? was : folge;
    uint32_t nf = gesp ? S_GRAU : S_TEXT_W;
    const void *wer = az_wer(k, einzeln ? f0i : 500000 + az_n(bl, "kopf", -1));
    if (unter[0]) {
        name_zeichnen(nx, ry + 39, 2, 28, 24, nf, name, rechts - nx, fok, wer);
        text_passend(nx, ry + 72, 0, 24, 18, gesp ? S_TEXT2 : S_GRAU, unter, rechts - nx);
    } else name_zeichnen(nx, cy + 10, 2, 28, 24, nf, name, rechts - nx, fok, wer);
    if (warn) {
        int wx = ox + 16 + 58, wy = ry + AL_KOPF, ww = ow - 16 - 58 - 16, wh = AL_WARN - 12;
        if (wjb) gold11(wx, wy, ww, wh, 12, 1);
        else { flaeche f = { false, V2(135, N_ROT, .22f, 0x2A0D0D, .55f), N_ROT, 1, 1, 1, 0, 0 }; flaeche_zeichnen(wx, wy, ww, wh, 12, &f); }
        symbol(SYM_WARNUNG, wx + 16, wy + wh / 2 - 16, 32, wjb ? S_GOLD : N_ROT);
        passend p = einpassen(0, 26, 26, 20, warn, ww - 16 - 32 - 16 - 16, 2); p.lh = p.gr + 4;
        int ty = wy + (wh - p.z.n * p.lh) / 2 + p.gr - 4;
        for (int i = 0; i < p.z.n; i++) text(wx + 16 + 32 + 16, ty + i * p.lh, 0, p.gr, wjb ? S_GOLD_T : 0xFFD0CE, p.z.z[i]);
    }
}
static void az_teil_zeile(int ox, int ow, int ry, const cJSON *t, int k, bool fok)   /* al_teil_zeile */
{
    int ei = az_t_e(t); const cJSON *f = az_e(ei); int cy = ry + AL_TEIL / 2;
    if (fok) fokus11(ox, ry, ow, AL_TEIL, 12, 2);
    bool gesp = az_gesperrt(ei);
    int eb = az_n(t, "eb", 1), ein = eb == 3 ? 44 : 0;
    haken42(ox + 74 + ein, cy - 21, az_wahl(ei) ? 2 : 0, gesp, k == 7 || az_b(f, "j"));
    int nx = ox + 74 + ein + 42 + 16, xr = ox + ow - 16;
    if (eb == 2) { bild_kachel11(nx, cy - 18, 36, 8, az_bild_e(az_s(f, "i")), k, az_s(f, "n"), gesp ? .55f : 1.f); nx += 36 + 12; }
    const char *gr = gesp ? "–" : az_s(f, "g");
    text_rechts(xr, cy + 10, 1, 26, S_TEXT_W, gr);
    const char *ok = az_ort_lang(az_s(f, "o"));
    int gw = textbreite(1, 26, gr); if (gw < 116) gw = 116;
    int okx = xr - gw - 16; ort_kaestchen(okx, cy, ok);
    int rechts = okx - ort_kaestchen_breite(ok) - 16;
    const char *name = az_s(t, "n"), *g = gesp ? az_sperrgrund(ei) : "";
    const char *zu = gesp && g[0] ? gesperrt_text(g) : az_s(f, "s");
    int zb = zu[0] ? textbreite(0, 24, zu) : 0;
    /* wie al_teil_zeile (1.3): langer Sperrgrund "nur mit dem Spiel" kurz; der Name geht vor dem grauen Zusatz */
    if (gesp && zb && az_b(f, "nms") && textbreite(2, 26, name) + 14 + zb > rechts - nx) {
        zu = T("Gesperrt: nur mit dem Spiel", "Locked: only with the game"); zb = textbreite(0, 24, zu);
    }
    int nmax = rechts - nx - (zb ? zb + 14 : 0); if (nmax < (rechts - nx) / 2) nmax = (rechts - nx) / 2;
    /* 1.8 wie al_teil_zeile (da_Chris86 09.12.2026 22:29): eine rote Folge bleibt immer stehen, dann wird der Name gekürzt */
    if (zb && !gesp && textbreite(2, 22, name) > nmax && !az_ist(az_s(f, "a"), "r")) { zb = 0; nmax = rechts - nx; }
    int nb = name_zeichnen(nx, cy + 10, 2, 26, 22, gesp ? S_GRAU : S_TEXT_W, name, nmax, fok, az_wer(k, ei));
    if (zb) text_passend(nx + nb + 14, cy + 10, 0, 24, 18, gesp ? S_TEXT2 : S_GRAU, zu, rechts - nx - nb - 14);
}
static void az_kasten(const cJSON *tv, int x, int y, int w, int h)   /* al_kasten mit den Daten des Hintergrunds */
{
    const cJSON *ka = az_o(tv, "kasten"); k_absatz ab[6]; int n = 0; const cJSON *p;
    cJSON_ArrayForEach(p, az_o(ka, "abs")) {
        if (n >= 6) break;
        const char *sy = az_s(p, "sym"), *fr = az_s(p, "f");
        ab[n].frage = fr[0] ? fr : NULL; ab[n].text = az_s(p, "t"); ab[n].farbe = (uint32_t)az_d(p, "fc", N_TEXT);
        ab[n].sym = !sy[0] ? NULL : az_ist(sy, "JAILBREAK") ? SYM_JAILBREAK : az_ist(sy, "WARNUNG") ? SYM_WARNUNG : az_ist(sy, "SCHLOSS") ? SYM_SCHLOSS : SYM_INFO;
        n++;
    }
    kasten_status_art = az_n(ka, "st_art", 0); kasten_status = az_s(ka, "st")[0] ? az_s(ka, "st") : NULL;
    int k = az_n(ka, "k", 0);
#if defined(PS5_APP) && defined(GPU)
    ak_setzen(az_b(ka, "mitbild") ? az_s(ka, "i") : NULL);   /* NEU 2.0: Spielbild im Hintergrund */
#endif
    kasten_zeichnen(x, y, w, h, az_b(ka, "mitbild") ? az_bild_e(az_s(ka, "i")) : NULL, k, az_s(ka, "t"), az_s(ka, "u"), ab, n,
                    az_wer(k, 900000 + az_n(tv, "mb", 0) * 1000 + az_n(tv, "mt", -1) + 1));
}
/* Prüfung TB1 (27.12.2026): "rtt" ist ein Fenster der Zeilen - rtt[j] = Zeile rt0+j, rtn = alle Zeilen, rtf = echte Stelle der Markierung.
 * Ohne die Felder (alte ELF) ist rtt die ganze Liste. NULL = die markierte Zeile steht nicht in den Daten (dann wird sie auch nicht angehakt) */
static const cJSON *az_rt_mk(const cJSON *tv) { return cJSON_GetArrayItem(az_o(tv, "rtt"), az_n(tv, "rtf", 0) - az_n(tv, "rt0", 0)); }
static uint32_t az_rt_farbe(const char *c) { return az_ist(c, "d") ? S_GRAU : az_ist(c, "r") ? N_ROT : az_ist(c, "y") ? S_GOLD : S_GRUEN; }   /* wie rt_teil_daten uf */
/* ==== NEU 2.0 (Spez "Liste in der geöffneten Kachel", da_Chris86 26.12.2026 13:49): Übersicht, geöffnete Kachel, Raster der Aufnahmen und
 * Statusleiste wie am Fernseher (kacheln.c schirm_kacheln/rt_seite_offen, seiten_11.h statusleiste11) - gleiche Maße und dieselben
 * Zeichenbausteine (rt_symbol, rt_haken, rt_absaetze, bild_kachel11, kk_holen, karte11 ...). Die Daten schickt der Hintergrund (fern_tv.h
 * fd_reiter: stl, rtt, rkopf, rtu, rras, info, kasten). Bedient wird weiter über den Hintergrund ("pad"). */
#ifdef PS5_APP   /* die ELF entpackt pic0 in zeichnen.c (pic0_laden) - in der App ist dieser Teil nicht übersetzt */
#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include "../probelauf/fremd/bcdec.h"
#endif
/* breites Startbildschirm-Bild (pic0) vom Hintergrund (/hgbild?id=, Sonys pic0.dds BC7 bzw. pic0.png) - entpackt wie pic0_laden (zeichnen.c):
 * je Bildpunkt ein 4x4-Block gemittelt (bei 3840 breit jeder zweite Block), auf 16:9 ergänzt (nie gestreckt). Ein eigener Faden holt es,
 * das Zeichnen wartet nie; bis es da ist, steht das quadratische Kachelbild da. */
static uint32_t ap_le32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* Prüfung 748 P3-12: gleich nach dem Entpacken auf höchstens 960 x 540 (Flächenmittel, ganze Schritte) - gezeigt wird das Bild mit
 * 444 x 250; so bleibt der Auffüllpuffer klein und der Speicher weit unter der 150-MB-Grenze. Gibt px oder das neue Bild zurück. */
static unsigned char *ap_klein(unsigned char *px, int *pw, int *ph)
{
    int w = *pw, h = *ph, st = (w + 959) / 960, s2 = (h + 539) / 540;
    if (s2 > st) st = s2;
    if (st <= 1) return px;
    int nw = w / st, nh = h / st; if (nw < 1) nw = 1; if (nh < 1) nh = 1;
    unsigned char *q = GROSS_MALLOC((size_t)nw * (size_t)nh * 4);
    if (q) for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) {
        unsigned long c[4] = { 0 }, n = 0;
        for (int yy = y * st; yy < (y + 1) * st && yy < h; yy++) for (int xx = x * st; xx < (x + 1) * st && xx < w; xx++) {
            const unsigned char *o = px + ((size_t)yy * (size_t)w + (size_t)xx) * 4; c[0] += o[0]; c[1] += o[1]; c[2] += o[2]; c[3] += o[3]; n++;
        }
        unsigned char *z = q + ((size_t)y * (size_t)nw + (size_t)x) * 4; if (!n) n = 1;
        z[0] = (unsigned char)(c[0] / n); z[1] = (unsigned char)(c[1] / n); z[2] = (unsigned char)(c[2] / n); z[3] = (unsigned char)(c[3] / n);
    }
    stbi_image_free(px);   /* GROSS_MALLOC und stb nehmen denselben Speicher */
    if (!q) return NULL;
    *pw = nw; *ph = nh; return q;
}
static unsigned char *ap_entpacken(unsigned char *d, size_t n, int *w, int *h)
{
    unsigned char *px = NULL; int pw = 0, ph = 0;
    if (n >= 148 && !memcmp(d, "DDS ", 4)) {
        uint32_t hh = ap_le32(d + 12), ww = ap_le32(d + 16), fmt = !memcmp(d + 84, "DX10", 4) ? ap_le32(d + 128) : 0;
        if ((fmt == 98 || fmt == 99) && ww >= 16 && hh >= 16 && ww <= 8192 && hh <= 8192 && ww % 4 == 0 && hh % 4 == 0 && n >= 148 + (size_t)ww * hh) {
            int bx = (int)ww / 4, by = (int)hh / 4, st = bx / 480 > 1 ? bx / 480 : 1;
            pw = bx / st; ph = by / st;
            px = GROSS_MALLOC((size_t)pw * (size_t)ph * 4);
            for (int y = 0; px && y < ph; y++) for (int x = 0; x < pw; x++) {
                unsigned char blk[64]; unsigned r = 0, g = 0, b = 0, a = 0;
                bcdec_bc7(d + 148 + ((size_t)(y * st) * (size_t)bx + (size_t)(x * st)) * 16, blk, 16);
                for (int i = 0; i < 16; i++) { r += blk[i * 4]; g += blk[i * 4 + 1]; b += blk[i * 4 + 2]; a += blk[i * 4 + 3]; }
                unsigned char *z = px + ((size_t)y * (size_t)pw + (size_t)x) * 4; z[0] = (unsigned char)(r / 16); z[1] = (unsigned char)(g / 16); z[2] = (unsigned char)(b / 16); z[3] = (unsigned char)(a / 16);
            }
        }
    } else {
        int iw = 0, ih = 0, ic = 0, c = 0;
        if (n > 8 && n < 0x7FFFFFFF && d[0] == 0x89 && d[1] == 'P' && stbi_info_from_memory(d, (int)n, &iw, &ih, &ic) && iw > 0 && ih > 0 && iw <= 4096 && ih <= 4096 && (long long)iw * ih <= 3840LL * 2160)
            px = stbi_load_from_memory(d, (int)n, &pw, &ph, &c, 4);
    }
    if (!px || pw <= 0 || ph <= 0) { if (px) stbi_image_free(px); return NULL; }
    px = ap_klein(px, &pw, &ph); if (!px) return NULL;   /* Prüfung 748 P3-12: erst verkleinern, dann auffüllen */
    int tw = pw, th = ph;
    if ((long)pw * 9 > (long)ph * 16 + pw / 50) th = pw * 9 / 16; else if ((long)pw * 9 + ph / 50 < (long)ph * 16) tw = ph * 16 / 9;
    if (tw != pw || th != ph) {
        unsigned char *q = GROSS_MALLOC((size_t)tw * (size_t)th * 4);
        if (q) {
            memset(q, 0, (size_t)tw * (size_t)th * 4);
            int ox = (tw - pw) / 2, oy = (th - ph) / 2;
            for (int y = 0; y < ph; y++) memcpy(q + ((size_t)(y + oy) * (size_t)tw + (size_t)ox) * 4, px + (size_t)y * (size_t)pw * 4, (size_t)pw * 4);
        }
        stbi_image_free(px);
        if (!q) return NULL;
        px = q; pw = tw; ph = th;
    }
    *w = pw; *h = ph;
    return px;
}
static pthread_mutex_t ap_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t ap_c = PTHREAD_COND_INITIALIZER;
static char ap_auftrag[16]; static bool ap_faden_an;
static struct { char id[16]; unsigned char *px; int w, h, st; } ap_post;   /* st: 0 nichts, 1 Bild, 2 keins */
static void *ap_faden(void *x)
{
    (void)x;
    for (;;) {
        char id[16];
        pthread_mutex_lock(&ap_m); while (!ap_auftrag[0]) pthread_cond_wait(&ap_c, &ap_m); memcpy(id, ap_auftrag, sizeof id); ap_auftrag[0] = 0; pthread_mutex_unlock(&ap_m);
        char *b = NULL; size_t bn = 0; int st = 0;
        for (int v = 0; v < 6; v++) {
            if (!az_schl[0]) { SDL_Delay(300); continue; }
            char p[96]; snprintf(p, sizeof p, "/hgbild?id=%s&k=%s", id, az_schl);
            st = az_http("GET", p, NULL, &b, &bn, 8000);
            if (st == 200 || st == 404 || st == 400) break;
            free(b); b = NULL; SDL_Delay(400);
        }
        int w = 0, h = 0; unsigned char *px = st == 200 && b && bn > 148 ? ap_entpacken((unsigned char *)b, bn, &w, &h) : NULL;
        free(b);
        pthread_mutex_lock(&ap_m);
        if (ap_post.px) stbi_image_free(ap_post.px);
        snprintf(ap_post.id, sizeof ap_post.id, "%s", id); ap_post.px = px; ap_post.w = w; ap_post.h = h; ap_post.st = px ? 1 : 2;   /* Prüfung 760 P3-6: auch wenn der Hintergrund sechsmal nicht antwortet - sonst bliebe der Rahmen leer */
        pthread_mutex_unlock(&ap_m);
        neu_zeichnen();
    }
    return NULL;
}
static char ap_id[16]; static int ap_st, ap_bw, ap_bh; static SDL_Surface *ap_b;   /* nur im Hauptfaden: das zuletzt gewünschte Bild */
static SDL_Surface *az_pic0(const char *id, int w, int h)
{
    if (!id || !id[0] || strlen(id) >= sizeof ap_id) return NULL;
    if (strcmp(ap_id, id)) {
        if (ap_b) SDL_FreeSurface(ap_b);
        ap_b = NULL; ap_st = 0; snprintf(ap_id, sizeof ap_id, "%s", id);
        pthread_mutex_lock(&ap_m);
        if (!ap_faden_an) { pthread_t t; if (pthread_create(&t, NULL, ap_faden, NULL) == 0) { pthread_detach(t); ap_faden_an = true; } }
        snprintf(ap_auftrag, sizeof ap_auftrag, "%s", id); pthread_cond_signal(&ap_c);
        pthread_mutex_unlock(&ap_m);
        return NULL;
    }
    if (ap_st == 0) {
        unsigned char *px = NULL; int pw = 0, ph = 0, st = 0;
        pthread_mutex_lock(&ap_m);
        if (ap_post.st && !strcmp(ap_post.id, id)) { st = ap_post.st; px = ap_post.px; pw = ap_post.w; ph = ap_post.h; ap_post.px = NULL; ap_post.st = 0; }
        pthread_mutex_unlock(&ap_m);
        if (st == 1) { int ow, oh, pab = pic0_ausschnitt(w, h, pw, &ph); bild_zielgroesse(w, h, pw, ph, &ow, &oh); ap_b = bild_verkleinert_wh(px + (size_t)pab * (size_t)pw * 4, pw, ph, ow, oh); ap_bw = w; ap_bh = h; stbi_image_free(px); }   /* NEU 2.0: 4K-Größe */
        ap_st = st == 1 && ap_b ? 1 : st ? 2 : 0;
    }
    return ap_st == 1 && ap_bw == w && ap_bh == h ? ap_b : NULL;
}
static eintrag *az_aufn_e(const char *aub)   /* "AUB..." -> Eintrag mit AufnBild "AUF..." (bild_kachel11 wie in der ELF) */
{
    if (!aub || strlen(aub) < 4 || strncmp(aub, "AUB", 3)) return NULL;
    eintrag *e = a_hole(fa, sizeof *e); memset(e, 0, sizeof *e); e->AufnBild = a_fmt(fa, "AUF%s", aub + 3); return e;
}
/* breitbild11: pic0 ganz auf dunklem Grund, sonst das quadratische Bild (f) mittig, ohne Bild das Bereichssymbol */
static int az_breitbild(int x, int y, int w, int h, const char *pk, const eintrag *f, bool mit, int k, const char *name)   /* mit: es gibt einen Eintrag (auch ohne Bild -> Buchstaben); Rückgabe wie breitbild11 */
{
    flaeche d = { false, V1(0x0D1119, .92f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 18, &d);
    SDL_Surface *b = pk && pk[0] ? az_pic0(pk, w, h) : NULL;
    if (b) { surf_rund(b, x, y, w, h, 18); return 1; }
    if (h == RT_IB_H && pk && pk[0] && strlen(pk) < sizeof ap_id && ap_st == 0) return 2;   /* kommt noch */
    bool kopf = h == RT_IB_H;   /* Kopf der Info-Karte: Kachelbild links, Name daneben (rt_ib_text) */
    int s = h - (kopf ? 32 : 40), bx = kopf ? x + 16 : x + (w - s) / 2, by = y + (h - s) / 2;
    if (f || mit) bild_kachel11(bx, by, s, 16, f, k, name, 1.f);
    else rt_symbol(bx, by, s, k, 1.f);
    return 0;
}
static int az_kasten_abs(const cJSON *ka, k_absatz *ab)   /* Absätze des Kastens (wie az_kasten) */
{
    int n = 0; const cJSON *p;
    cJSON_ArrayForEach(p, az_o(ka, "abs")) {
        if (n >= 8) break;   /* NEU 2.0: bis 8 (Info-Karte: Ampel-Satz dazu, rt_info_ergaenzen) */
        const char *sy = az_s(p, "sym"), *fr = az_s(p, "f");
        ab[n].frage = fr[0] ? fr : NULL; ab[n].text = az_s(p, "t"); ab[n].farbe = (uint32_t)az_d(p, "fc", N_TEXT);
        ab[n].sym = !sy[0] ? NULL : az_ist(sy, "JAILBREAK") ? SYM_JAILBREAK : az_ist(sy, "WARNUNG") ? SYM_WARNUNG : az_ist(sy, "SCHLOSS") ? SYM_SCHLOSS
                  : az_ist(sy, "HAKEN") ? SYM_HAKEN : az_ist(sy, "NEU") ? SYM_NEU : SYM_INFO;
        n++;
    }
    return n;
}
/* statusleiste11 (seiten_11.h) aus tv.stl - NEU 2.0 (da_Chris86 26.12.2026 19:38): dieselbe Zeichenfunktion wie am Fernseher
 * (statusleiste11_d, nichts weglassen - nur kürzen); hier werden nur die Daten aus dem Hintergrund eingefüllt */
static bool az_stl_daten(const cJSON *tv, stl11 *dd)
{
    const cJSON *s = az_o(tv, "stl");
    if (!s) return false;
    stil11_laden();
    stl11 d; memset(&d, 0, sizeof d);
    d.mn = az_s(s, "m");
    const char *mu = az_s(s, "mu");   /* "CFI-7216 · 14.23" (Modellnummer nur, wenn sie mit CFI beginnt) bzw. nur die Firmware */
    if (!strncmp(mu, "CFI", 3)) { const char *p = strstr(mu, " · "); d.nr = p ? a_kopie_n(fa, mu, (size_t)(p - mu)) : mu; d.fw = p ? p + strlen(" · ") : ""; }
    else { d.nr = ""; d.fw = mu; }
    int bi = az_n(s, "b", -1); d.kb = bi >= 0 && bi < 6 ? &b11_kon[bi] : NULL;
    d.la = az_n(s, "la", 0); d.lt = az_s(s, "lt"); d.jk = az_s(s, "jk"); d.jt = az_s(s, "jt");
    const cJSON *z; cJSON_ArrayForEach(z, az_o(s, "lw")) {
        if (d.nl >= 4) break;
        d.lwn[d.nl] = az_s(z, "n"); d.fr[d.nl] = (long long)az_d(z, "f", 0); d.ge[d.nl] = (long long)az_d(z, "g", 0); d.nl++;
    }
    *dd = d; return true;
}
static int az_statusleiste(const cJSON *tv, int xl, int ty, int th) { stl11 d; return az_stl_daten(tv, &d) ? statusleiste11_d(&d, xl, ty, th) : BREITE - R11_X; }
static int az_statusleiste_min(const cJSON *tv, int th, int smax) { stl11 d; return az_stl_daten(tv, &d) ? statusleiste11_min_d(&d, th, smax) : 0; }   /* NEU 2.0 (Prüfung 750 Nr. 8) */
static int az_statusleiste_tv(int xl, int ty, int th) { return az_statusleiste(az_o(AZ, "tv"), xl, ty, th); }   /* NEU 2.0: für rueckwahl.h (Sicherungsseite) */
static int az_statusleiste_min_tv(int th, int smax) { return az_statusleiste_min(az_o(AZ, "tv"), th, smax); }
/* ---- geöffnete Kachel: Info-Karte links (rt_info_karte) - NEU 2.0 (Vorlage 26.12.2026, wie die ELF): "… zusammen" (info.sum), Aufteilung je
 * Bereich (info.auf), Kennung · Ort (rtk, ort), unten der Kasten "△ Alles von diesem Spiel wählen" (alz/alt/alu); der Text zur markierten Zeile
 * nur in ganzen Absätzen, so viele wie passen (nichts halb abgeschnitten) */
static void az_info_karte(const cJSON *tv, const cJSON *ti, int x, int y, int w, int h, bool raster)
{
    karte11(x, y, w, h, 20);
    const cJSON *ik = az_o(tv, "info"), *ka = az_o(tv, "kasten");
    int tx = x + 28, bw = w - 56, iy = y + 26, ih = raster ? bw * 9 / 16 : RT_IB_H, unten = y + h - 26;   /* E-2712-20: wie rt_info_karte */
    k_absatz ab[8]; int n = az_kasten_abs(ka, ab);
    int tk = az_n(ti, "k", 1), br = 0;
    const char *ai = az_s(ik, "ai"), *ii = az_s(ik, "i");
    SDL_Surface *abb = raster && ai[0] ? kk_holen(ai, bw, bw * 9 / 16) : NULL;
    if (abb) { flaeche fd = { false, V1(0x0D1119, .92f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(tx, iy, bw, ih, 18, &fd); surf_rund(abb, tx, iy, bw, bw * 9 / 16, 18); }
    else {
        if (!raster && tk != 7) leuchten(tx, iy, bw, ih, 18, 26, S_TUERKIS, .22f);
        if (raster) {   /* markierter Eintrag (rtf): Aufnahme -> AUF-Bild, sonst sein Kachelbild; es gibt ihn immer, wenn das Raster Einträge hat */
            const cJSON *mo = az_rt_mk(tv); const char *mi = az_s(mo, "i");   /* TB1 */
            az_breitbild(tx, iy, bw, ih, NULL, az_n(mo, "a", 0) == 2 ? az_aufn_e(mi) : mi[0] ? az_bild_e(mi) : NULL, mo != NULL, 4, az_s(ik, "n"));
        }
        else if (az_s(ik, "zi")[0]) br = az_breitbild(tx, iy, bw, ih, az_s(ik, "zpk"), az_bild_e(az_s(ik, "zi")), true, tk, az_s(ik, "n"));   /* NEU 2.0: Bild der markierten Zeile (rt_info_bild) */
        else br = az_breitbild(tx, iy, bw, ih, az_s(ik, "pk"), ii[0] ? az_bild_e(ii) : NULL, az_b(ik, "ib"), tk, az_s(ik, "n"));   /* ib: rt_bild liefert einen Eintrag */
    }
    const char *nm = raster ? az_s(ik, "an") : az_s(ik, "n");
    /* ---- Befund LS4/LS6 (ui_loesch 27.12.2026, wie rt_info_karte am Fernseher): erst alle Höhen, dann zeichnen. Fester farbiger Statuskasten
     * unten (über dem Kasten "Alles …", wie 1.9) statt Ampel-Satz im Text; der Text zur markierten Zeile fällt nie mehr ganz weg - reicht der
     * Platz nicht, entfallen Kennung/Ort, Herkunft, Aufteilung, Überschrift, Größe·Ort, dann läuft er als eine Zeile durch */
    int alz = az_n(ik, "alz", 0), ahs = 30, aux = tx + 14 + ahs + 14, aub = bw - (aux - tx) - 14, sh_a = 0;
    bool mit_a = !raster && az_o(ik, "alz");
    passend asp; memset(&asp, 0, sizeof asp);
    if (mit_a) { asp = einpassen(0, 19, 19, 16, az_s(ik, "alu"), aub, 3); asp.lh = asp.gr + 5; sh_a = 16 + 24 + 6 + asp.z.n * asp.lh + 12; }
    int sy_a = unten - sh_a, unten_s = mit_a ? sy_a - 18 : unten;
    int st_art = az_n(ka, "st_art", 0); const char *st = az_s(ka, "st");
    int sh_s = rt_statuskasten(tx, unten_s, bw, st_art, st, false), text_unten = sh_s ? unten_s - sh_s - 18 : unten_s;
    passend tp = einpassen(3, 30, 30, 22, nm, bw, 2); tp.lh = tp.gr + 6;
    int kh = raster ? ih + 16 + tp.z.n * tp.lh + 4 + 34 : ih + 14;
    const char *sum = raster ? "" : az_s(ik, "sum"), *au = sum[0] ? az_s(ik, "auf") : "", *hk = raster ? "" : az_s(ik, "rth"), *ko = "";
    passend ap; memset(&ap, 0, sizeof ap);
    if (au[0]) { ap = einpassen(0, 19, 19, 16, au, bw, 2); ap.lh = ap.gr + 7; }
    if (!raster) { const char *kn = az_s(ik, "rtk"), *ort = az_s(ik, "ort"); ko = VERB(fa, kn, kn[0] && ort[0] ? " · " : "", ort); }
    const char *zn = raster ? "" : az_s(ik, "zn"), *zo = raster ? "" : az_s(ik, "zo");
    int mind = rt_text_mind(bw, ab, n), min_t = mind > 0 ? 34 : 0;
    #define AZ_IK_OBEN (iy + kh + (au[0] ? ap.z.n * ap.lh + 10 : 0) + (ko[0] ? 30 : 0) + (zn[0] ? 42 : 0) + (zo[0] ? 32 : 0))
    if (AZ_IK_OBEN + mind > text_unten) zo = "";
    if (AZ_IK_OBEN + mind > text_unten) ko = "";
    if (AZ_IK_OBEN + mind > text_unten && au[0] && ap.z.n > 1) { ap = einpassen(0, 19, 19, 16, au, bw, 1); ap.lh = ap.gr + 7; }
    if (AZ_IK_OBEN + mind > text_unten) au = "";
    if (AZ_IK_OBEN + min_t > text_unten) zn = "";
    #undef AZ_IK_OBEN
    int yy = iy + kh;
    if (raster) {
        for (int i = 0; i < tp.z.n; i++) text(tx, iy + ih + 16 + tp.gr - 2 + i * tp.lh, 3, tp.gr, S_TEXT_W, tp.z.z[i]);
        text_passend(tx, yy - 12, 0, 22, 18, S_GRAU, az_s(ik, "au"), bw);
    } else {   /* Kopf: Name, "152,3 GB zusammen" (ohne "sum" - älterer Hintergrund - die Größe allein), Herkunft; darunter die Aufteilung je Bereich */
        rt_ib_text(tx, iy, bw, br != 0, nm, sum[0] ? sum : az_s(ik, "gi"), hk);
        if (au[0]) {
            for (int i = 0; i < ap.z.n; i++) text(tx, yy + ap.gr + i * ap.lh, 0, ap.gr, S_GRAU, ap.z.z[i]);
            yy += ap.z.n * ap.lh + 10;
        }
        if (ko[0]) { text_passend(tx, yy + 20, 0, 19, 16, S_GRAU2, ko, bw); yy += 30; }
    }
    if (mit_a) {   /* Kasten "Alles von diesem Spiel wählen" mit dem Haken, wie △ ihn setzen würde - ganz unten */
        flaeche f = { false, V1(0x36D4DC, .07f), S_TUERKIS, .75f, .75f, 2, 0, 0 }; flaeche_zeichnen(tx, sy_a, bw, sh_a, 14, &f);
        rt_haken(tx + 14, sy_a + 16, ahs, alz < 0 ? 0 : alz, alz < 0, false);
        text_passend(aux, sy_a + 16 + 22, 1, 20, 16, S_TEXT_W, az_s(ik, "alt"), aub);
        for (int i = 0; i < asp.z.n; i++) text(aux, sy_a + 16 + 24 + 6 + asp.gr - 2 + i * asp.lh, 0, asp.gr, S_TEXT2, asp.z.z[i]);
    }
    rt_statuskasten(tx, unten_s, bw, st_art, st, true);
    unten = text_unten;
    if (zn[0]) { text_passend_satz(tx, yy + 30, 1, 22, 18, S_TEXT_W, zn, bw); yy += 42; }
    if (zo[0]) { text_passend(tx, yy + 22, 0, 20, 16, S_GRAU, zo, bw); yy += 32; }   /* Größe · Ort der markierten Zeile */
    rt_text_feld(tx, yy, bw, unten, ab, n, az_wer(az_n(ka, "k", 0), 800000 + az_n(tv, "rb", -1) * 1000 + az_n(tv, "rtf", 0) + 1));
}
/* ---- Zeilenliste rechts (rt_zeilen_liste, rt_zeilen_bauen, rt_zeile, rt_streifen) - NEU 2.0 (Vorlage 26.12.2026, wie die ELF): kompakte Zeilen
 * (RTZ_Z11) ohne Bildchen - Haken links, Name, Unterzeile, Größe rechts; der Bilderstreifen (RTZ_S11) hängt nur an der letzten
 * Aufnahmen-Zeile (dort schickt der Hintergrund "aufb") */
typedef struct { int art, i, y, seite; } az_rz;   /* art 0 Überschrift, 1 Zeile, 2 Bilderstreifen */
static int az_zeilen_bauen(const cJSON *q, bool ueber, bool imb, int oh, az_rz *z, int *seiten)
{
    int n = 0, nz = cJSON_GetArraySize(q), y = 0, seite = 0, gap = RTZ_GAP11, letzte_g = -99;
    for (int i = 0; i < nz; i++) {
        const cJSON *o = cJSON_GetArrayItem(q, i); int g = az_n(o, "grp", 0);
        bool mit_ueb = ueber && g != letzte_g, mit_str = !imb && cJSON_IsArray(az_o(o, "aufb"));
        int h = (mit_ueb ? RTZ_U11 + 4 : 0) + RTZ_Z11 + (mit_str ? gap + RTZ_S11 : 0);
        if (y > 0 && y + h > oh) { seite++; y = 0; if (ueber) mit_ueb = true; }
        if (mit_ueb) { z[n++] = (az_rz){ 0, i, y, seite }; y += RTZ_U11 + 4; }
        z[n++] = (az_rz){ 1, i, y, seite }; y += RTZ_Z11;
        if (mit_str) { y += gap; z[n++] = (az_rz){ 2, i, y, seite }; y += RTZ_S11; }
        y += gap; letzte_g = g;
    }
    *seiten = seite + 1;
    return n;
}
static void az_zeile(int x, int y, int w, int h, const cJSON *o, bool fok)
{
    bool gesp = az_b(o, "x"); int kl = az_n(o, "kl", 0);   /* Klappstand wie rt_zeile */
    if (kl == 3) { x += RTZ_EIN; w -= RTZ_EIN; }
    const char *nm = az_s(o, "n"), *un = az_s(o, "u"), *kz = az_s(o, "kz");
    if (kz[0] && !gesp) un = un[0] ? VERB(fa, kz, " · ", un) : kz;
    if (fok) { leuchten(x, y, w, h, 14, 16, S_TUERKIS, .40f); flaeche fl = { false, V1(0x2D73D6, .26f), S_TUERKIS, 1, 1, 3, 0, 0 }; flaeche_zeichnen(x, y, w, h, 14, &fl); }
    else { flaeche fl = { true, V1(0x19232E, .70f), 0x5B9BF0, .16f, .16f, 2, 0, 0 }; flaeche_zeichnen(x, y, w, h, 14, &fl); }
    int hs = 32, hx = x + 16;
    rt_haken_oder_pfeil(hx, y + (h - hs) / 2, hs, az_n(o, "z", 0), gesp || az_b(o, "sl"), az_b(o, "j"), az_b(o, "ne"));
    const char *gr = az_s(o, "sz");
    int gw = textbreite(2, 22, gr);
    text_rechts(x + w - 22, y + h / 2 + 8, 2, 22, gesp ? S_GRAU : S_TEXT_W, gr);
    { int ow_ = rt_ort_kaestchen(x + w - 22 - gw - 14, y + h / 2, az_s(o, "ort")); if (ow_) gw += 14 + ow_; }   /* F7 (ui_loesch 27.12.2026, wie rt_zeile): Ort links neben der Größe */
    int tx = hx + hs + 18; tx += rt_klapp_pfeil(tx, y + h / 2, kl);
    if (az_b(o, "zb")) { const char *zi = az_s(o, "i"); int zs = h - 16; bild_kachel11(tx, y + 8, zs, 10, zi[0] ? az_bild_e(zi) : NULL, az_n(o, "k", 2), nm, gesp ? .55f : 1.f); tx += zs + 16; }   /* 22:43: Bild des Spiels */
    int tb = x + w - 22 - gw - 24 - tx;
    const void *wer = az_wer(az_n(o, "k", 0), 700000 + az_n(o, "e", 0));   /* NEU 2.0 (wie rt_zeile): Laufschrift in der markierten Zeile */
    if (un[0]) {
        name_zeichnen(tx, y + 28, 1, 22, 18, gesp ? S_GRAU : S_TEXT_W, nm, tb, fok, wer);
        text_passend_satz(tx, y + 52, 0, 17, 14, az_rt_farbe(az_s(o, "c")), un, tb);
    } else name_zeichnen(tx, y + h / 2 + 8, 1, 22, 18, gesp ? S_GRAU : S_TEXT_W, nm, tb, fok, wer);
}
static void az_streifen(int x, int y, int w, const cJSON *aufb)
{
    int bh = RTZ_S11, bw = bh * 16 / 9, gap = 12, n = (w + gap) / (bw + gap), q = 0; const cJSON *a;
    cJSON_ArrayForEach(a, aufb) {
        if (q >= n) break;
        int bx = x + q * (bw + gap);
        flaeche d = { false, V1(0x0D1119, .92f), 0x5B9BF0, .20f, .20f, 2, 0, 0 }; flaeche_zeichnen(bx, y, bw, bh, 12, &d);
        SDL_Surface *s = cJSON_IsString(a) ? kk_holen(a->valuestring, bw, bw * 9 / 16) : NULL;
        if (s) surf_rund(s, bx, y, bw, bh, 12);
        q++;
    }
}
static void az_zeilen_liste(const cJSON *tv, int x, int y0, int w, int ph)
{
    const cJSON *q = az_o(tv, "rtt");
    int ox = x + 24, ow = w - 48, oy = y0 + 64, oh = ph - 82, seiten = 1, nz = cJSON_GetArraySize(q), fo = az_n(tv, "rtf", 0) - az_n(tv, "rt0", 0);   /* TB1: Stelle im Fenster */
    bool ueber = az_b(tv, "rtu"), imb = az_n(tv, "rb", -1) >= 0;
    az_rz *z = a_hole(fa, sizeof(az_rz) * (size_t)(3 * nz + 4));
    int n = az_zeilen_bauen(q, ueber, imb, oh, z, &seiten), fs = 0;
    for (int i = 0; i < n; i++) if (z[i].art == 1 && z[i].i == fo) fs = z[i].seite;
    int sges = az_n(tv, "rtsn", 0) > 0 ? az_n(tv, "rtsn", 0) : seiten, sg = az_rt_mk(tv) && az_n(tv, "rtsi", -1) >= 0 ? az_n(tv, "rtsi", 0) : fs;   /* TB1: Seiten der ganzen Liste (ELF) */
    {   /* Kopfzeile wie am Fernseher (rt_liste_kopf), rechts "Seite x von y" */
        const char *zt = az_s(tv, "rkopf"), *st = NULL; int sw = 0;
        if (sges > 1) { st = a_fmt(fa, T("Seite %d von %d", "page %d of %d"), sg + 1, sges); sw = textbreite(0, 24, st) + 24; text_rechts(x + w - 24, y0 + 40, 0, 24, S_GRAU, st); }
        text_passend(ox, y0 + 40, 0, 24, 19, S_GRAU, zt, ow - sw);
    }
    if (nz == 0) { text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here.")); return; }
    for (int i = 0; i < n; i++) {
        if (z[i].seite != fs) continue;
        int y = oy + z[i].y; const cJSON *o = cJSON_GetArrayItem(q, z[i].i);
        if (z[i].art == 0) text_gesperrt(ox + 4, y + 22, 1, 17, S_GRAU2, gross11(az_s(o, "grpn")), .16f);
        else if (z[i].art == 1) az_zeile(ox, y, ow, RTZ_Z11, o, z[i].i == fo);
        else az_streifen(ox + 4, y, ow - 4, az_o(o, "aufb"));
    }
}
/* ---- Raster der Aufnahmen (rt_aufn_raster): 5 Spalten 16:9, ganze Zeilen, Seiten */
static void az_aufn_raster(const cJSON *tv, int x, int y0, int w, int ph)
{
    const cJSON *q = az_o(tv, "rtt"), *ik = az_o(tv, "info");
    int o0 = az_n(tv, "rt0", 0), n = cJSON_IsNumber(cJSON_GetObjectItem(tv, "rtn")) ? az_n(tv, "rtn", 0) : o0 + cJSON_GetArraySize(q);   /* TB1: echte Stellen */
    int fo = az_n(tv, "rtf", 0), gap = 16, cw = (w - 48 - (RTA_SP - 1) * gap) / RTA_SP, ch = cw * 9 / 16;
    int zl = (ph - 96 - 18 + gap) / (ch + gap); if (zl < 1) zl = 1;
    int proseite = az_n(tv, "rtps", 0) > 0 ? az_n(tv, "rtps", 0) : RTA_SP * zl, seiten = (n + proseite - 1) / proseite, s = fo / proseite;   /* TB1: ps vom Fernseher */
    if (seiten < 1) seiten = 1;
    {
        const char *ii = az_s(ik, "i"), *rbt = az_s(tv, "rbt");
        if (!rbt[0]) rbt = az_s(tv, "rbn");
        bild_kachel11(x + 24, y0 + 18, 60, 12, ii[0] ? az_bild_e(ii) : NULL, az_n(tv, "rr", 0) == 1 ? 6 : 1, az_s(ik, "n"), 1.f);
        int gw = az_n(tv, "rgw", -1); if (gw < 0) { gw = 0; const cJSON *o; cJSON_ArrayForEach(o, q) if (az_n(o, "z", 0) == 2) gw++; }   /* TB1: Zahl vom Fernseher (rgw), nicht aus dem Fenster */
        int sw = 0;
        if (seiten > 1) { const char *st = a_fmt(fa, T("Seite %d von %d", "page %d of %d"), s + 1, seiten); sw = textbreite(0, 24, st) + 24; text_rechts(x + w - 24, y0 + 56, 0, 24, S_GRAU, st); }
        int tx = x + 24 + 60 + 16, tb = x + w - 24 - sw - tx;
        text_passend_satz(tx, y0 + 46, 1, 28, 20, S_TEXT_W, VERB(fa, az_s(ik, "n"), " › ", rbt), tb);
        if (cJSON_IsString(cJSON_GetObjectItem(tv, "rrz"))) text_passend(tx, y0 + 76, 0, 22, 18, S_GRAU, az_s(tv, "rrz"), tb);   /* TB3/TB4: fertige zweite Zeile vom Fernseher */
        else text_passend(tx, y0 + 76, 0, 22, 18, S_GRAU, VERB(fa, az_s(tv, "rbz")[0] ? az_s(tv, "rbz") : VERB(fa, a_fmt(fa, "%d", n), EINTRAEGE(n)), " · ", az_s(tv, "rbg"), " · ",
                                                         gw ? a_fmt(fa, T("%d gewählt", "%d selected"), gw) : T("nichts gewählt", "nothing selected")), tb);
    }
    int gx = x + 24, gy = y0 + 96;
    for (int i = s * proseite; i < n && i < (s + 1) * proseite; i++) {
        int qq = i - s * proseite, cx = gx + (qq % RTA_SP) * (cw + gap), cy = gy + (qq / RTA_SP) * (ch + gap);
        const cJSON *o = cJSON_GetArrayItem(q, i - o0); if (!o) continue;   /* TB1: nicht im Fenster - nichts zeichnen */
        bool fok = i == fo, gesp = az_b(o, "x");
        if (fok) leuchten(cx, cy, cw, ch, 16, 18, S_TUERKIS, .45f);
        flaeche d = { false, V1(0x0D1119, .92f), fok ? S_TUERKIS : 0x5B9BF0, fok ? 1.f : .22f, fok ? 1.f : .22f, fok ? 4 : 2, 0, 0 }; flaeche_zeichnen(cx, cy, cw, ch, 16, &d);
        int bwi = cw - (fok ? 8 : 4);
        SDL_Surface *b = az_n(o, "a", 0) == 2 && az_s(o, "i")[0] ? kk_holen(az_s(o, "i"), bwi, bwi * 9 / 16) : NULL;
        if (b) surf_rund(b, cx + (fok ? 4 : 2), cy + (fok ? 4 : 2), bwi, bwi * 9 / 16, 13);
        else rt_aufn_symbol(cx, cy, cw, ch, az_b(o, "v"), az_b(o, "rs"));
        rt_aufn_unterschrift(cx, cy, cw, ch, az_s(o, "n"), az_b(o, "v"));
        rt_haken(cx + cw - 10 - 36, cy + 10, 36, az_n(o, "z", 0) == 2 ? 2 : 0, gesp, az_b(o, "j"));
    }
#if defined(ANZEIGE) && defined(PS5_APP)
    for (int i = s * proseite; i < n && i < (s + 2) * proseite; i++) { const cJSON *o = cJSON_GetArrayItem(q, i - o0); if (o && az_n(o, "a", 0) == 2) kb_warm(az_s(o, "i")); }
#endif
}
/* ---- geöffnete Kachel (rt_seite_offen) samt Fußleiste wie schirm_liste */
static void az_seite_offen(const cJSON *tv, const cJSON *ti, int y0, int ph)
{
    int lx = R11_X, lw = 500, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    bool raster = az_b(tv, "rras");
#if defined(ANZEIGE) && defined(PS5_APP)
    if (!raster) {   /* Bilder der Zeilen vorab holen */
        const cJSON *o; int m = 0;
        cJSON_ArrayForEach(o, az_o(tv, "rtt")) { if (m++ > 60) break; const cJSON *a;   /* NEU 2.0: die Zeilen haben keine Bildchen mehr - nur der Streifen */ cJSON_ArrayForEach(a, az_o(o, "aufb")) if (cJSON_IsString(a)) kb_warm(a->valuestring);
            if (az_b(o, "zb")) kb_warm(az_s(o, "i")); }   /* 22:43: Zeilen mit dem Bild ihres Spiels */
        kb_warm(az_s(az_o(tv, "info"), "zi"));
    } else kb_warm(az_s(az_o(tv, "info"), "ai"));
#endif
    az_info_karte(tv, ti, lx, y0, lw, ph, raster);
    karte11(rx, y0, rw, ph, 20);
    if (raster) az_aufn_raster(tv, rx, y0, rw, ph); else az_zeilen_liste(tv, rx, y0, rw, ph);
#if defined(PS5_APP) && defined(GPU)
    { const cJSON *ka = az_o(tv, "kasten"); ak_setzen(az_b(ka, "mitbild") ? az_s(ka, "i") : NULL); }   /* Spielbild im Hintergrund wie bisher */
#endif
    const cJSON *lv = az_o(AZ, "leiste");
    bool auswahl = az_b(lv, "auswahl");
    if (!optionen_offen && !fuss11_opt_app) {
        const cJSON *mo = az_rt_mk(tv);   /* TB1 */
        bool imb = az_n(tv, "rb", -1) >= 0, auf = !imb && az_b(mo, "o"); int rr = az_n(tv, "rr", 0), kl = imb ? 0 : az_n(mo, "kl", 0);
        fl_knopf tn[7] = { { KN_X, NULL, auf ? T("Öffnen", "Open") : !imb && az_b(mo, "rh") ? T("Zurückholen", "Restore") : T("Haken setzen", "Tick") }, { kl == 1 ? -2 : -3, NULL, kl == 1 ? T("Aufklappen", "Expand") : kl ? T("Zuklappen", "Collapse") : NULL },
                           { KN_DREIECK, NULL, !imb && az_n(az_o(tv, "info"), "alz", 0) < 0 ? NULL : imb ? T("Alle an/aus", "All on/off") : rr == 2 ? T("Alle an/aus", "All on/off") : rr == 1 ? T("Ganze App", "Whole app") : T("Ganzes Spiel", "Whole game") },
                           { -1, "L1R1", T("Reiter", "Tab") }, { -1, "L2R2", az_n(tv, "rtsn", 2) > 1 ? T("Seite", "Page") : NULL }, { KN_O, NULL, imb ? T("Zurück", "Back") : T("Zur Übersicht", "To overview") }, { KN_TOUCH, NULL, T("Backup", "Backup") } };
        { const char *gew = az_s(tv, "gew"); fuss_gewaehlt11 = gew[0] ? gew : NULL; }   /* NEU 2.0 (Vorlage): "Gewählt: …" dieser Kachel, wie die ELF */
        fuss_liste11(tn, 7, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    } else fuss_liste11(NULL, 0, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    hinweis_ueber = FUSS11_Y - 16; fuss11_ohne_version = true; hinweis_mx11 = R11_X + (BREITE - 2 * R11_X) / 2;
    fuss11(NULL, 0, NULL);
    if (az_b(tv, "opt")) az_optionen(tv); else az_opt_lokal = -1;
}
/* NEU 2.0 (N5): Kacheln in der TV-App - gezeichnet wie schirm_kacheln (kacheln.c) aus den Daten des Hintergrunds (AZ_LISTE.reiter,
 * tv.rr/rf/ro). Bedient wird über den Hintergrund (Tasten gehen als "pad" hin, az_lf_seite). */
static int az_kt_py = 0;
static const cJSON *az_titel_liste(const cJSON *tv) { return az_o(cJSON_GetArrayItem(az_o(AZ_LISTE, "reiter"), az_n(tv, "rr", 0)), "t"); }
/* NEU 2.0 (wie rt_kachel_zustand): 0 nichts, 1 teilweise, 2 alles gewählt - ohne Gesperrtes, das nie mitgeht ("bl") */
static int az_titel_zustand(const cJSON *t)
{
    int w = 0, m = 0; const cJSON *b, *u;
    cJSON_ArrayForEach(b, az_o(t, "bl")) cJSON_ArrayForEach(u, az_o(b, "t")) { if (az_b(u, "bl")) continue; m++; if (az_wahl(az_t_e(u))) w++; }
    return w == 0 ? 0 : w >= m ? 2 : 1;
}
static void az_titel_zahlen(const cJSON *t, int *gw, int *ze)
{
    *gw = 0; *ze = 0; const cJSON *b, *u;
    cJSON_ArrayForEach(b, az_o(t, "bl")) cJSON_ArrayForEach(u, az_o(b, "t")) { (*ze)++; if (az_wahl(az_t_e(u))) (*gw)++; }
}
static int az_reiterleiste(const cJSON *tv, int ty, int th)   /* NEU 2.0: Rückgabe = rechte Kante (statusleiste) */
{
    int x = R11_X, cy = ty + th / 2, rr = az_n(tv, "rr", 0);
    x += kappe11(x, cy, "L1", S_TEXT2) + 8;
    static const int sym_k[3] = { 1, 6, 5 };
    const char *nmr[3], *labr[3]; int grund[3], nw[3], nmax = 0;   /* NEU 2.0 (Prüfung 750 Nr. 8): wie rt_reiterleiste - kompakt neben der Statusleiste */
    for (int r = 0; r < 3; r++) {
        const cJSON *ro = cJSON_GetArrayItem(az_o(AZ_LISTE, "reiter"), r);
        nmr[r] = az_s(ro, "name"); labr[r] = a_fmt(fa, "%d", cJSON_GetArraySize(az_o(ro, "t")));
        {   /* NEU 2.0 (wie rt_reiterleiste, 1.9 "n von m"): Kacheln mit Auswahl von allen Kacheln */
            int g = 0, gt, zt; const cJSON *t; cJSON_ArrayForEach(t, az_o(ro, "t")) { az_titel_zahlen(t, &gt, &zt); if (gt) g++; }
            if (g) labr[r] = a_fmt(fa, T("%d von %d", "%d of %d"), g, cJSON_GetArraySize(az_o(ro, "t")));
        }
        grund[r] = 6 + 44 + 8 + textbreite(2, 24, labr[r]) + 14 + 6; nw[r] = textbreite(1, 24, nmr[r]) + 8;
    }
    int stufe = reiter11_stufe(3, grund, nw, rr, x, 20 + kappe11(0, -100, "R1", 0), reiter11_grenze(az_statusleiste_min(tv, th, 10)), reiter11_grenze(az_statusleiste_min(tv, th, 11)), &nmax);
    if (stufe > 0) {   /* F-065: wie rt_reiterleiste */
        for (int r = 0; r < 3; r++) { labr[r] = reiter11_kurz(labr[r]); grund[r] = 6 + 44 + 8 + textbreite(2, 24, labr[r]) + 14 + 6; }
        stufe = reiter11_stufe(3, grund, nw, rr, x, 20 + kappe11(0, -100, "R1", 0), reiter11_grenze(az_statusleiste_min(tv, th, 10)), reiter11_grenze(az_statusleiste_min(tv, th, 11)), &nmax);
    }
    for (int r = 0; r < 3; r++) {
        bool akt = r == rr, name = stufe == 0 || akt;
        int ng = 24; const char *nm = name && akt && stufe == 2 ? reiter11_name(nmr[r], nmax, &ng) : nmr[r], *lab = labr[r];
        int w = 6 + 44 + 8 + (name ? textbreite(1, ng, nm) + 8 : 0) + textbreite(2, 24, lab) + 14;
        if (akt) { leuchten(x, ty, w, th, th / 2, 16, S_BLAU, .4f); rund(x, ty, w, th, th / 2, S_BLAU); flaeche d = { false, V1(0x0D1119, .6f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 6, cy - 17, 44, 34, 12, &d); }
        else { flaeche f = { true, V1(0x19232E, .62f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, ty, w, th, th / 2, &f); }
        const bild11 *b = &b11_sym_k[kat_index11(sym_k[r])];
        if (b->px && b->w > 0 && b->h > 0) { int bw = 36, bh = 36 * b->h / b->w; if (bh > 30) { bh = 30; bw = 30 * b->w / b->h; } bild11_zeichnen(b, x + 10 + (36 - bw) / 2, cy - bh / 2, bw, bh, 0); }
        int tx = x + 6 + 44 + 8;
        if (name) { text(tx, gl11(ty, th, ng), 1, ng, akt ? S_TEXT_W : S_TEXT, nm); tx += textbreite(1, ng, nm) + 8; }
        text(tx, gl11(ty, th, 24), 2, 24, akt ? S_TEXT_W : S_GRAU, lab);
        x += w + 6;
    }
    return x + 20 + kappe11(x + 20, cy, "R1", S_TEXT2);
}
static void az_schirm_kacheln(const cJSON *tv)   /* NEU 2.0 (Spez Punkt 2): wie schirm_kacheln - ohne Erklärspalte, Statusleiste; seit 26.12.2026 3 Reihen zu 10 (RT_SP11) */
{
    hintergrund11();
    const cJSON *lv = az_o(AZ, "leiste"); int gw = az_n(lv, "n", 0);
    {   /* Kopf wie schirm_kacheln */
        int cy = R11_O + 22, x = R11_X;
        x += logo11(x, cy - 22) + 24; rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
        /* NEU 2.0 (wie 1.9 und schirm_kacheln): "2 ausgewählt · 181 Byte" - derselbe Text wie in der Liste ("kurz") */
        const char *pt = az_s(lv, "kurz")[0] ? az_s(lv, "kurz") : gw == 0 ? T("Nichts ausgewählt", "Nothing selected") : a_fmt(fa, T("%d ausgewählt", "%d selected"), gw);
        int pw = 24 + 34 + 12 + textbreite(1, 26, pt) + 24, px = BREITE - R11_X - pw;
        const char *ot = T("Optionen", "Options"); int ow = 12 + 42 + 12 + textbreite(1, 26, ot) + 22, ox = px - 16 - ow;
        int pb = warn_pillen11_breite(22), xr = ox - 12;
        int tb = xr - x - 24 - pb > 160 ? xr - x - 24 - pb : 160, tg = 30; const char *ti = T("Was soll weg?", "What should go?"); while (tg > 22 && textbreite(1, tg, ti) > tb) tg--;   /* F-065: russischer Titel war abgeschnitten */
        ti = kuerzen(1, tg, ti, tb);
        text(x, gl11(cy - 22, 44, tg), 1, tg, S_TEXT, ti); x += textbreite(1, tg, ti) + 24;
        x = warn_pillen11_bis(x, cy, xr);
        version_kopf11(x + 8, ox - 16, cy);
        /* F10 (ui_loesch 27.12.2026, wie schirm_kacheln und 1.9 jbp = jbw && k == 7): goldene Pille, wenn ein Jailbreak-Eintrag gewählt ist und
         * der Reiter Weiteres (dort steht der Jailbreak in 2.0) offen ist */
        bool jbw = false; { const char *wl = az_s(AZ, "wahl"); for (size_t i = 0; wl[i]; i++) if (wl[i] == '1' && az_b(az_e((int)i), "j")) jbw = true; }
        bool jbp = jbw && az_n(tv, "rr", 0) == 2;
        if (jbp) gold11(px, cy - 25, pw, 50, 25, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .05f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(px, cy - 25, pw, 50, 25, &f); }
        symbol(SYM_HAKEN, px + 24, cy - 17, 34, gw ? (jbp ? S_GOLD : S_SYM) : S_GRAU2);
        text(px + 24 + 34 + 12, gl11(cy - 25, 50, 26), 1, 26, gw ? S_TEXT_W : S_GRAU, pt);
        { flaeche f = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(ox, cy - 25, ow, 50, 25, &f); }
        knopf11(KN_OPT, ox + 12, cy, S_TEXT_W);
        text(ox + 12 + 42 + 12, gl11(cy - 25, 50, 26), 1, 26, S_TEXT_W, ot);
    }
    int ty = R11_O + 50 + 20, th = 46;
    az_statusleiste(tv, az_reiterleiste(tv, ty, th), ty, th);
    int y0 = ty + th + 20, ph = FUSS11_Y - 20 - y0, lx = R11_X, lw = BREITE - 2 * R11_X;
    karte11(lx, y0, lw, ph, 20);
    int rr = az_n(tv, "rr", 0); const cJSON *tl = az_titel_liste(tv); int nt = cJSON_GetArraySize(tl);
    const char *kopf_zt = az_s(cJSON_GetArrayItem(az_o(AZ_LISTE, "reiter"), rr), "zt");
    if (az_n(AZ, "hg_g", 0) > 0) kopf_zt = VERB(fa, kopf_zt, a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), az_n(AZ, "hg_n", 0), az_n(AZ, "hg_g", 0)));   /* NEU 2.0 (wie 1.9) */
    int ox = lx + 24, ow = lw - 48 - 14, oy = y0 + 56, oh = y0 + ph - 12 - oy, gap = RT_GAP11, tw = (ow - (RT_SP11 - 1) * gap) / RT_SP11, tht = RT_TH11(tw);
    const char *rf = az_s(tv, "rf");
    typedef struct { int i, x, y; } azk; azk *r = a_hole(fa, sizeof(azk) * (size_t)(nt * 2 + 4)); int nr = 0, y = 0, sp = 0, ab = -9, fr = -1, inst = 0, npk = 0, ohk = 0;
    { const cJSON *t; cJSON_ArrayForEach(t, tl) { if (az_b(t, "inst")) inst++; else if (az_b(t, "ok")) ohk++; else if (az_b(t, "np")) npk++; } }   /* np: nicht installiert, nur Installationsdateien (ktitel.nur_pkg) */
    for (int i = 0; i < nt; i++) {
        const cJSON *t = cJSON_GetArrayItem(tl, i); int a = rr == 2 ? 0 : az_b(t, "inst") ? 1 : az_b(t, "ok") ? 4 : az_b(t, "np") ? 3 : 2;
        if (a != ab) { if (sp) { y += tht + gap; sp = 0; } if (rr != 2) { r[nr++] = (azk){ a == 1 ? -1 : a == 2 ? -2 : -a, ox, y }; y += RT_UEB11; } ab = a; }
        if (az_ist(az_s(t, "id"), rf)) fr = nr;
        r[nr++] = (azk){ i, ox + sp * (tw + gap), y };
        if (++sp == RT_SP11) { y += tht + gap; sp = 0; }
    }
    int gesamt = 0; for (int q = 0; q < nr; q++) { int hq = r[q].y + (r[q].i < 0 ? RT_UEB11 : tht); if (hq > gesamt) gesamt = hq; }
    if (fr >= 0) { if (r[fr].y < az_kt_py) az_kt_py = r[fr].y - (fr > 0 && r[fr - 1].i < 0 ? RT_UEB11 : 0); if (r[fr].y + tht > az_kt_py + oh) az_kt_py = r[fr].y + tht - oh; }
    if (az_kt_py > gesamt - oh) az_kt_py = gesamt - oh;
    if (az_kt_py < 0) az_kt_py = 0;
    {   /* der Bildlauf beginnt immer mit einer ganzen Zeile (Überschrift oder Kacheln) */
        int s0 = 0;
        for (int q = 0; q < nr; q++) if (r[q].y <= az_kt_py && r[q].y > s0) s0 = r[q].y;
        while (fr >= 0 && r[fr].y + tht > s0 + oh) { int nx = 1 << 30; for (int q = 0; q < nr; q++) if (r[q].y > s0 && r[q].y < nx) nx = r[q].y; if (nx == 1 << 30) break; s0 = nx; }
        for (int q = 0; q < nr; q++) if (r[q].i < 0 && r[q].y + RT_UEB11 == s0 && (fr < 0 || r[fr].y + tht <= r[q].y + oh)) s0 = r[q].y;
        az_kt_py = s0;
    }
    {   /* Kopfzeile: links Anzahl, Größe, Sortierung; rechts "Seite x von y"; dazwischen klein grau der △-Hinweis */
        int seiten = gesamt > oh ? (gesamt + oh - 1) / oh : 1, s = az_kt_py + oh >= gesamt ? seiten : (az_kt_py + oh / 2) / oh + 1;   /* NEU 2.0: gerundet (Bildlauf in ganzen Reihen) */
        if (s > seiten) seiten = s;
        const char *st = seiten > 1 ? a_fmt(fa, T("Seite %d von %d", "page %d of %d"), s, seiten) : "";
        int sw = st[0] ? textbreite(0, 24, st) : 0, zw = textbreite(0, 24, kopf_zt), zmax = lw - 48 - (sw ? sw + 32 : 0);
        if (st[0]) text_rechts(lx + lw - 24, y0 + 40, 0, 24, S_GRAU, st);
        if (zw > zmax) zw = zmax;
        text_passend(lx + 24, y0 + 40, 0, 24, 20, S_GRAU, kopf_zt, zw);
        if (nt > 0) {
            const char *hs = az_s(az_o(tv, "kasten"), "st");
            int hx = lx + 24 + zw + 40, hb = lx + lw - 24 - (sw ? sw + 40 : 0) - hx;
            if (hs[0] && hb > 220) text_passend_satz(hx, y0 + 39, 0, 20, 16, S_GRAU2, hs, hb);
        }
    }
    if (nt == 0) text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here."));
    clip_y0 = oy - 6; clip_y1 = oy + oh + 6;
    for (int q = 0; q < nr; q++) {
        int yy = oy + r[q].y - az_kt_py; if (yy < oy - 6 || yy + (r[q].i < 0 ? RT_UEB11 : tht) > oy + oh + 6) continue;   /* nur ganz Sichtbares */
        if (r[q].i < 0 && (q + 1 >= nr || oy + r[q + 1].y - az_kt_py + (r[q + 1].i < 0 ? RT_UEB11 : tht) > oy + oh + 6)) continue;   /* Überschrift nur mit ihren Kacheln */
        if (r[q].i == -1) { text_gesperrt(r[q].x, yy + 21, 1, 20, S_GRAU2, VERB(fa, T("INSTALLIERT", "INSTALLED"), a_fmt(fa, " · %d", inst)), .12f); continue; }
        if (r[q].i == -4) { text_gesperrt(r[q].x, yy + 21, 1, 20, S_GRAU2, VERB(fa, gross11(T("Programme ohne Kachel", "Apps without a tile")), a_fmt(fa, " · %d", ohk)), .12f); continue; }
        if (r[q].i == -3) { text_gesperrt(r[q].x, yy + 21, 1, 20, S_GRAU2, VERB(fa, T("NICHT INSTALLIERT · NUR INSTALLATIONSDATEIEN", "NOT INSTALLED · INSTALL FILES ONLY"), a_fmt(fa, " · %d", npk)), .12f); continue; }
        if (r[q].i == -2) { text_gesperrt(r[q].x, yy + 21, 1, 20, S_GRAU2, VERB(fa, T("NICHT MEHR AUF DER KONSOLE · NUR NOCH RESTE", "NO LONGER ON THE CONSOLE · LEFTOVERS ONLY"), a_fmt(fa, " · %d", nt - inst - npk - ohk)), .12f); continue; }
        const cJSON *t = cJSON_GetArrayItem(tl, r[q].i); int x = r[q].x, w = tw, h = tht, s = RT_BILD11, bx = x + (w - s) / 2, kat = az_n(t, "k", 1);
        bool fok = q == fr;
        if (fok) { leuchten(x, yy, w, h, 16, 18, S_TUERKIS, .45f); rund(x, yy, w, h, 16, S_TUERKIS); flaeche d = { false, V1(0x163052, .96f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 4, yy + 4, w - 8, h - 8, 13, &d); }
        else { flaeche f = { true, V1(0x19232E, .85f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, yy, w, h, 16, &f); }
        if (rr == 2) { const bild11 *b = &b11_sym_k[kat_index11(kat == 2 ? 2 : kat == 3 ? 3 : kat == 4 ? 4 : kat == 7 ? 7 : kat == 6 ? 6 : 5)];
            if (b->px && b->w > 0) { int bw = s * 3 / 4, bh = bw * b->h / b->w; bild11_zeichnen(b, x + (w - bw) / 2, yy + 10 + (s - bh) / 2, bw, bh, 0); } }
        else if (az_b(t, "us")) usb_kachel11(bx, yy + 10, s, 12);   /* E-2712-18 */
        else { const char *bi = az_s(t, "i"); bild_kachel11(bx, yy + 10, s, 12, bi[0] ? az_bild_e(bi) : NULL, kat, az_s(t, "n"), 1.f); }
        /* NEU 2.0 (3 Reihen, wie rt_kachel): Name und Größe ohne Gesperrtes ("gn", sonst "g"); "n von m gewählt" entfällt - der Haken oben rechts zeigt es */
        int g2, ze; az_titel_zahlen(t, &g2, &ze);
        const char *gn = az_s(t, "gn");
        int ny = kachel_name_zeichnen(x + w / 2, yy + 10 + s + 21, w - 14, az_s(t, "n"), fok, az_wer(kat, 900000 + r[q].i), 10);   /* wie rt_kachel */
        text_mitte_passend(x + w / 2, ny + 22, 2, 19, 15, S_TUERKIS, az_d(t, "b", -1) < 0 ? T("wird gezählt", "counting") : gn[0] ? gn : az_s(t, "g"), w - 20);
        if (g2) rt_kachel_haken(x, yy, w, az_titel_zustand(t));   /* NEU 2.0: teilweise gewählt mit eigenem Zeichen (rt_kachel_zustand) */
        if (kat == 7) { flaeche r2 = { false, V1(0, 0), 0x6B5520, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, yy, w, h, 16, &r2); }
    }
    clip_y0 = 0; clip_y1 = 1 << 30;
#if defined(ANZEIGE) && defined(PS5_APP)
    {   /* Selbstprüfung 27.12.2026 (U1): nach den sichtbaren Kacheln die Bilder ALLER Kacheln von Spiele und Medien vorab bereitlegen (holen und
         * entpacken, sobald Zeit ist) - Reiterwechsel und Blättern zeigen sie dann sofort. 1.9 hielt die Zeilenbilder fest im Speicher. */
        int sv = RT_BILD11, m = 0;
        for (int r2 = 0; r2 < 2; r2++) { const cJSON *t2; cJSON_ArrayForEach(t2, az_o(cJSON_GetArrayItem(az_o(AZ_LISTE, "reiter"), r2), "t")) {
            if (++m > 200) break;
            const char *bi = az_s(t2, "i"); if (bi[0]) kk_vorbereiten(bi, sv, sv); } }
    }
#endif
    if (gesamt > oh) {
        int sx = lx + lw - 16, sy0 = y0 + 56, sh0 = y0 + ph - 14 - sy0, tb = sh0 * oh / gesamt; if (tb < 40) tb = 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(sx, sy0, 6, sh0, 3, &sb); }
        int py = az_kt_py < gesamt - oh ? az_kt_py : gesamt - oh;
        rund(sx, sy0 + (sh0 - tb) * py / (gesamt - oh > 0 ? gesamt - oh : 1), 6, tb, 3, S_GRAU2);
    }
#if defined(PS5_APP) && defined(GPU)
    { const cJSON *ka = az_o(tv, "kasten"); ak_setzen(az_b(ka, "mitbild") ? az_s(ka, "i") : NULL); }   /* Spielbild der markierten Kachel im Hintergrund wie bisher */
#endif
    bool auswahl = az_b(lv, "auswahl");
    fl_knopf tn[6] = { { KN_X, NULL, T("Kachel öffnen", "Open tile") },
                       { KN_DREIECK, NULL, T("Alle an/aus", "All on/off") },   /* NEU 2.0 (wie die ELF): △ gilt für alle Kacheln des Reiters */
                       { -1, "L1R1", T("Reiter", "Tab") }, { -1, "L2R2", T("Seite", "Page") }, { KN_O, NULL, T("Zurück", "Back") }, { KN_TOUCH, NULL, T("Backup", "Backup") } };
    if (!az_b(tv, "opt")) fuss_liste11(tn, 6, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    else fuss_liste11(NULL, 0, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    hinweis_ueber = FUSS11_Y - 16; fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2;
    fuss11(NULL, 0, NULL);
    if (az_b(tv, "opt")) az_optionen(tv); else az_opt_lokal = -1;
}
static void az_schirm_liste(const cJSON *tv)
{
    hintergrund11();
    bilder_neu = 0;   /* NEU 2.0: wie schirm_liste - PC-Vorschau: je Bild höchstens 2 neue Bilder (auf der PS5 holt der Bildfaden) */
    /* NEU 2.0 (N5): Kacheln; eine geöffnete Kachel zeigt ihre Blöcke (Bereich je Block) */
    const cJSON *az_rr = az_o(AZ_LISTE, "reiter"), *az_ti = NULL;
    if (az_rr) {
        const char *ro = az_s(tv, "ro"); if (!ro[0]) { az_schirm_kacheln(tv); return; }
        const cJSON *q; cJSON_ArrayForEach(q, az_titel_liste(tv)) if (az_ist(az_s(q, "id"), ro)) az_ti = q;
    }
    const cJSON *si = az_o(tv, "sicht"); int sn = cJSON_GetArraySize(si);
    int az_lf_gilt = !az_rr && az_lf_an && az_lf_fg == az_n(AZ_LISTE, "fg", -1) && az_lf_lv == az_n(AZ_LISTE, "lv", -1);   /* NEU 1.4: lokale Markierung gilt nur fuer genau diese Listen-Fassung (fg Nachschau-Nr, lv Listenversion) */
    int ber = az_lf_gilt ? az_lf_fb : az_n(tv, "ber", 0);
    int k = ber >= 0 && ber < sn ? (int)cJSON_GetArrayItem(si, ber)->valuedouble : 1;
    const cJSON *bd = az_bereich(k), *bls = az_o(bd, "bl"); int nb = cJSON_GetArraySize(bls);
    if (az_ti) { bls = az_o(az_ti, "bl"); nb = cJSON_GetArraySize(bls); const cJSON *b0 = cJSON_GetArrayItem(bls, 0); if (b0) k = az_n(b0, "k", k); }   /* NEU 2.0 (N5) */
    bool teile = az_ti && cJSON_IsArray(az_o(tv, "rtt"));   /* NEU 2.0 (Spez Liste): geöffnete Kachel wie rt_seite_offen (az_seite_offen holt seine Bilder selbst) */
#if defined(ANZEIGE) && defined(PS5_APP)
    for (int wi = 0; !teile && wi < nb; wi++) {   /* NEU 1.4: Bilder des Reiters vorab holen - beim Scrollen nichts nachzuladen */
        const cJSON *wb = cJSON_GetArrayItem(bls, wi); kb_warm(az_s(wb, "i"));
        const cJSON *wt = az_o(wb, "t"); int wtn = cJSON_GetArraySize(wt);
        for (int wj = 0; wj < wtn; wj++) kb_warm(az_s(cJSON_GetArrayItem(wt, wj), "i"));
    }
#endif
    int mb = az_lf_gilt ? az_lf_ab : az_n(tv, "mb", 0), mt = az_lf_gilt ? az_lf_at : az_n(tv, "mt", -1);
    const cJSON *lv = az_o(AZ, "leiste"); int gw = az_n(lv, "n", 0);
    bool jbw = false; { const char *w = az_s(AZ, "wahl"); for (size_t i = 0; w[i]; i++) if (w[i] == '1' && az_b(az_e((int)i), "j")) jbw = true; }
    {   /* Kopf: Schriftzug | Was soll weg? ... Schritte, Auswahl-Pille */
        int cy = R11_O + 22, x = R11_X;
        x += logo11(x, cy - 22) + 24; rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
        const char *pt = az_s(lv, "kurz");
        int pw = 24 + 34 + 12 + textbreite(1, 26, pt) + 24, px = BREITE - R11_X - pw;
        {   /* NEU 1.5: wie die App - Titel und Warn-Pillen nur bis zum Optionen-Knopf */
            const char *ot0 = T("Optionen", "Options"); int xr = px - 16 - (12 + 42 + 12 + textbreite(1, 26, ot0) + 22) - 12;
            int pb = warn_pillen11_breite(22); if (x + textbreite(1, 30, T("Was soll weg?", "What should go?")) + 24 + pb > xr) pb = warn_pillen11_breite(18);
            int tb = xr - x - 24 - pb > 160 ? xr - x - 24 - pb : 160, tg = 30; const char *ti = T("Was soll weg?", "What should go?"); while (tg > 22 && textbreite(1, tg, ti) > tb) tg--;   /* F-065: russischer Titel war abgeschnitten */
            ti = kuerzen(1, tg, ti, tb);
            text(x, gl11(cy - 22, 44, tg), 1, tg, S_TEXT, ti); x += textbreite(1, tg, ti) + 24;
            x = warn_pillen11_bis(x, cy, xr);
        }
        bool jbp = jbw && k == 7;
        if (jbp) gold11(px, cy - 25, pw, 50, 25, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .05f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(px, cy - 25, pw, 50, 25, &f); }
        symbol(SYM_HAKEN, px + 24, cy - 17, 34, gw ? (jbp ? S_GOLD : S_SYM) : S_GRAU2);
        text(px + 24 + 34 + 12, gl11(cy - 25, 50, 26), 1, 26, gw ? S_TEXT_W : S_GRAU, pt);
        /* 1.4: Optionen-Knopf neben der Auswahl-Pille wie in der App (app.c, NEU 1.3) */
        const char *ot = T("Optionen", "Options");
        int ow = 12 + 42 + 12 + textbreite(1, 26, ot) + 22, ox = px - 16 - ow;   /* 1.4: Zeichen im Ring wie die Taste in der Fußleiste */
        { flaeche f = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(ox, cy - 25, ow, 50, 25, &f); }
        knopf11(KN_OPT, ox + 12, cy, S_TEXT_W);   /* NEU 1.4 (da_Chris86 25.11.2026): dasselbe Zeichen wie unten in der Leiste */
        text(ox + 12 + 42 + 12, gl11(cy - 25, 50, 26), 1, 26, S_TEXT_W, ot);
        if (az_rr) version_kopf11(x + 8, ox - 16, cy); else   /* NEU 2.0: Versions-Pille statt der Schritte */
        schritte11_passend(x, ox - 12, cy, 2);   /* 1.4: wie die App (1.3: sonst in Kurzform) */
    }
    int ty = R11_O + 50 + 20, th = 46;
    if (az_rr) az_statusleiste(tv, az_reiterleiste(tv, ty, th), ty, th);   /* NEU 2.0 (N5); Statusleiste (Spez Punkt 1) */
    else {   /* Reiter */
        int gws[8] = { 0 }, anz[8] = { 0 }; const cJSON *e; int ei = 0;
        cJSON_ArrayForEach(e, az_o(AZ_LISTE, "e")) { int kk = az_n(e, "k", -1); if (kk >= 0 && kk < 8) { anz[kk]++; if (az_wahl(ei)) gws[kk]++; } ei++; }
        const char *lab[8]; int gesamt = 0;
        for (int i = 0; i < sn && i < 8; i++) {
            int kk = (int)cJSON_GetArrayItem(si, i)->valuedouble, n = kk >= 0 && kk < 8 ? anz[kk] : 0, g = kk >= 0 && kk < 8 ? gws[kk] : 0;
            char z[48]; if (g) { if (n > 999) snprintf(z, sizeof z, T("%d von 999+", "%d of 999+"), g > 999 ? 999 : g); else snprintf(z, sizeof z, T("%d von %d", "%d of %d"), g, n); }
            else snprintf(z, sizeof z, n > 999 ? "999+" : "%d", n);
            lab[i] = a_kopie(fa, z);
            gesamt += 6 + 44 + 8 + textbreite(1, 24, kern_kat_name(kk)) + 8 + textbreite(2, 24, lab[i]) + 12 + 6;
        }
        int l1w = kappe11(0, -100, "L1", 0), frei = BREITE - 2 * R11_X - 2 * (l1w + 8) - 20;   /* NEU 1.4: Platz für das Leuchten vor R1 */
        bool kompakt = gesamt > frei;
        int x = R11_X, cy = ty + th / 2;
        x += kappe11(x, cy, "L1", S_TEXT2) + 8;
        for (int i = 0; i < sn && i < 8; i++) {
            int kk = (int)cJSON_GetArrayItem(si, i)->valuedouble; bool akt = i == ber, jb = kk == 7, name = !kompakt || akt;
            int w = 6 + 44 + 8 + (name ? textbreite(1, 24, kern_kat_name(kk)) + 8 : 0) + textbreite(2, 24, lab[i]) + 12;
            if (akt) {
                if (jb) { leuchten(x, ty, w, th, th / 2, 18, S_GOLD, .45f); rund(x, ty, w, th, th / 2, S_GOLD); }
                else { leuchten(x, ty, w, th, th / 2, 16, S_BLAU, .4f); rund(x, ty, w, th, th / 2, S_BLAU); }
                { flaeche d = { false, V1(0x0D1119, .6f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 6, cy - 17, 44, 34, 12, &d); }
            } else { flaeche f = { true, V1(0x19232E, .62f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, ty, w, th, th / 2, &f); }
            const bild11 *b = &b11_sym_k[kat_index11(kk)];
            if (b->px && b->w > 0 && b->h > 0) {   /* NEU 1.4 (da_Chris86 25.11.2026: "leicht eingedrückt der Controller"): im eigenen Seitenverhältnis statt in 36x30 gedrückt */
                int bw = 36, bh = 36 * b->h / b->w; if (bh > 30) { bh = 30; bw = 30 * b->w / b->h; }
                bild11_zeichnen(b, x + 10 + (36 - bw) / 2, cy - bh / 2, bw, bh, 0);
            }
            int tx = x + 6 + 44 + 8; uint32_t nf = akt ? (jb ? 0x241A05 : S_TEXT_W) : (jb ? S_GOLD : S_TEXT);
            if (name) { text(tx, gl11(ty, th, 24), 1, 24, nf, kern_kat_name(kk)); tx += textbreite(1, 24, kern_kat_name(kk)) + 8; }
            text(tx, gl11(ty, th, 24), 2, 24, akt ? nf : S_GRAU, lab[i]);
            x += w + 6;
        }
        kappe11(x + 20, cy, "R1", S_TEXT2);   /* NEU 1.4 (da_Chris86 25.11.2026): Abstand, damit R1 nicht im Leuchten des gewählten Reiters sitzt */
    }
    if (teile) { az_seite_offen(tv, az_ti, ty + th + 20, FUSS11_Y - 20 - (ty + th + 20)); return; }   /* NEU 2.0 (Spez Punkt 3/4): Info-Karte + Zeilenliste bzw. Raster */
    int y0 = ty + th + 20, ph = FUSS11_Y - 20 - y0, kw = 520, kx = BREITE - R11_X - kw, lx = R11_X, lw = kx - 24 - lx;
    karte11(lx, y0, lw, ph, 20);
    int ox = lx + 16, ow = lw - 16 - 30, oy = y0 + 56, oh = y0 + ph - 8 - oy;
    {
        int n = 0; const cJSON *e; cJSON_ArrayForEach(e, az_o(AZ_LISTE, "e")) if (az_n(e, "k", -1) == k) n++;
        const char *rf = k == 7 ? T("was der Jailbreak zum Starten braucht", "what the jailbreak needs to start") : az_ist(az_s(tv, "sort"), "az") ? "A–Z" : T("größte zuerst", "largest first");
        const cJSON *bgs = az_bereich(k); const char *gs = bgs ? az_s(bgs, "gs") : "";   /* NEU 1.9: Summe des Reiters */
        if (!gs) gs = "";
        const char *zt = VERB(fa, a_fmt(fa, "%d", n), EINTRAEGE(n), gs[0] ? " · " : "", gs, " · ", rf);
        if (az_ti) {   /* NEU 2.0 (N5): geöffnete Kachel */
            int ze = 0; const cJSON *b2; cJSON_ArrayForEach(b2, bls) ze += cJSON_GetArraySize(az_o(b2, "t"));
            zt = VERB(fa, az_s(az_ti, "n"), " · ", a_fmt(fa, "%d", ze), EINTRAEGE(ze), " · ", az_s(az_ti, "g"));
        }
        if (az_n(AZ, "hg_g", 0) > 0) zt = VERB(fa, zt, a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), az_n(AZ, "hg_n", 0), az_n(AZ, "hg_g", 0)));
        text_passend(lx + 24, y0 + 40, 0, 24, 20, S_GRAU, zt, lw - 48 - 260);
    }
    /* Zeilen wie al_zeilen: Kopf jedes Blocks, beim markierten Block mit mehreren Teilen die Teile darunter */
    typedef struct { int b, t, y, h; } azz;
    int cap = 8; { const cJSON *b; cJSON_ArrayForEach(b, bls) cap += 1 + cJSON_GetArraySize(az_o(b, "t")); }
    azz *z = a_hole(fa, sizeof(azz) * (size_t)cap); int nz = 0, yy = 0, bi = 0;
    { const cJSON *b; cJSON_ArrayForEach(b, bls) {
        bool wjb; int nt = cJSON_GetArraySize(az_o(b, "t")), hk = AL_KOPF + (az_block_warnung(b, &wjb) ? AL_WARN : 0);
        z[nz++] = (azz){ bi, -1, yy, hk }; yy += hk;
        if (bi == mb && nt > 1) for (int t = 0; t < nt; t++) { z[nz++] = (azz){ bi, t, yy, AL_TEIL }; yy += AL_TEIL; }
        yy += 3; bi++;
    } }
    int gesamt = nz ? z[nz - 1].y + z[nz - 1].h : 0, fz = -1;
    for (int i = 0; i < nz; i++) if (z[i].b == mb && z[i].t == mt) fz = i;
    if (fz >= 0) { if (z[fz].y < az_al_py) az_al_py = z[fz].y; if (z[fz].y + z[fz].h > az_al_py + oh) az_al_py = z[fz].y + z[fz].h - oh; }
    if (az_al_py > gesamt - oh) az_al_py = gesamt - oh;
    if (az_al_py < 0) az_al_py = 0;
    for (int i = 0; i < nz; i++) if (z[i].y >= az_al_py) { az_al_py = z[i].y; break; }
    int erster = -1, letzter = -1;
    if (nz == 0) text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here."));
    for (int i = 0; i < nz; i++) {
        if (z[i].y < az_al_py || z[i].y + z[i].h > az_al_py + oh) continue;
        int ry = oy + z[i].y - az_al_py; const cJSON *b = cJSON_GetArrayItem(bls, z[i].b);
        if (erster < 0) erster = z[i].b;
        letzter = z[i].b;
        int kb = az_n(b, "k", k);   /* NEU 2.0 (N5): Bereich des Blocks */
        if (z[i].t == -1) az_kopf_zeile(ox, ow, ry, b, kb, i == fz);
        else az_teil_zeile(ox, ow, ry, cJSON_GetArrayItem(az_o(b, "t"), z[i].t), kb, i == fz);
    }
    if (gesamt > oh) {
        int sx = lx + lw - 16, sy0 = y0 + 56, sh0 = y0 + ph - 14 - sy0, thh = sh0 * oh / gesamt; if (thh < 40) thh = 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(sx, sy0, 6, sh0, 3, &sb); }
        rund(sx, sy0 + (sh0 - thh) * az_al_py / (gesamt - oh > 0 ? gesamt - oh : 1), 6, thh, 3, S_GRAU2);
    }
    {
        const char *bz = nb == 0 || erster < 0 ? "" : erster == 0 && letzter == nb - 1 ? (nb == 1 ? T("1 Zeile", "1 row") : a_fmt(fa, T("%d Zeilen", "%d rows"), nb))
                                                    : a_fmt(fa, T("Zeile %d–%d von %d", "rows %d–%d of %d"), erster + 1, letzter + 1, nb);
        text_rechts(lx + lw - 38, y0 + 40, 0, 24, S_GRAU, bz);
    }
    az_kasten(tv, kx, y0, kw, ph);
    bool auswahl = az_b(lv, "auswahl");
    {
        const char *wt = T("Weiter zum Löschen", "Continue to delete");
        int bw = 24 + 32 + 16 + textbreite(1, 26, wt) + 24, bh = 60, bx = BREITE - R11_X - bw, by = FUSS11_Y + 22 - bh / 2;
        if (auswahl) { leuchten(bx, by, bw, bh, 16, 20, S_BLAU, .45f); flaeche f = F_HAUPT11(); flaeche_zeichnen(bx, by, bw, bh, 16, &f); }
        else { flaeche f = F_NEBEN11(); flaeche_zeichnen(bx, by, bw, bh, 16, &f); }
        ring(bx + 24 + 16, by + bh / 2, 14.5f, 1.8f, auswahl ? S_TEXT_W : S_GRAU2); symbol(SYM_KN_QUADRAT, bx + 24 + 9, by + bh / 2 - 7, 14, auswahl ? S_TEXT_W : S_GRAU2);
        text(bx + 24 + 32 + 16, gl11(by, bh, 26), 1, 26, auswahl ? S_TEXT_W : S_GRAU, wt);
    }
    if (!optionen_offen && !fuss11_opt_app) {   /* Tasten links - 1.8 (Vergleich Browser/Fernseher): unter dem Options-Fenster nicht, wie fuss11 seit 1.4 */
        int cy = FUSS11_Y + 22, x = R11_X;
        int nt_mb = mb >= 0 && mb < nb ? cJSON_GetArraySize(az_o(cJSON_GetArrayItem(bls, mb), "t")) : 0;
        bool im_block = nb > 0 && mt >= 0, teile = nb > 0 && mt < 0 && nt_mb > 1;
        struct { int art; const char *k, *t; } tn[7] = {
            { KN_X, NULL, T("Haken setzen", "Tick") }, { im_block ? -3 : teile ? -2 : 0, NULL, im_block ? T("Zurück zum Block", "Back to block") : teile ? T("Teile wählen", "Choose parts") : NULL },
            { KN_DREIECK, NULL, T("Alle an/aus", "All on/off") },
            { -1, "L1R1", az_rr ? T("Reiter", "Tab") : T("Bereich", "Area") }, { -1, "L2R2", T("Seite", "Page") }, { KN_O, NULL, az_rr ? T("Zur Übersicht", "To overview") : T("Zurück", "Back") } , { KN_TOUCH, NULL, T("Backup", "Backup") } };
        /* 1.7 (Rundgang in 6 Sprachen, Französisch): passt die Leiste nicht neben "Weiter zum Löschen", erst Schrift und Abstände kleiner */
        int fgr = 24, fab = 12;
        {
            const char *wt = T("Weiter zum Löschen", "Continue to delete");
            int grenze = BREITE - R11_X - (24 + 32 + 16 + textbreite(1, 26, wt) + 24) - 16;
            for (; fgr >= 18; fgr -= 2, fab = fgr >= 22 ? 12 : 8) {
                int s = x;
                for (int i = 0; i < 7; i++) {
                    if (!tn[i].t) continue;
                    int kq = tn[i].art >= 0 || tn[i].art <= -2 ? 42 : 0;
                    if (tn[i].art == -1) { char a[3] = { tn[i].k[0], tn[i].k[1], 0 }, b[3] = { tn[i].k[2], tn[i].k[3], 0 }; kq = textbreite(1, 22, a) + 14 + 12 + textbreite(1, 22, b) + 14; }
                    s += FUSS_PILLE_L + kq + 12 + textbreite(1, fgr, tn[i].t) + FUSS_PILLE_R + fab;
                }
                if (s - fab <= grenze || fgr == 18) break;
            }
        }
        for (int i = 0; i < 7; i++) {
            if (!tn[i].t) continue;
            int kw2 = tn[i].art >= 0 || tn[i].art <= -2 ? 42 : 0;
            char a[3] = { 0 }, b[3] = { 0 };
            if (tn[i].art == -1) { a[0] = tn[i].k[0]; a[1] = tn[i].k[1]; b[0] = tn[i].k[2]; b[1] = tn[i].k[3]; kw2 = textbreite(1, 22, a) + 14 + 12 + textbreite(1, 22, b) + 14; }
            int w = fuss_pille11(x, cy, kw2 + 12 + textbreite(1, fgr, tn[i].t)), xi = x + FUSS_PILLE_L;
            if (tn[i].art == -2 || tn[i].art == -3) { ring(xi + 21, cy, 19.5f, 1.6f, S_TEXT_W); symbol(tn[i].art == -2 ? SYM_RECHTS : SYM_LINKS, xi + 11, cy - 10, 20, S_TEXT_W); }
            else if (tn[i].art >= 0) knopf11((knopfart)tn[i].art, xi, cy, S_TEXT_W);
            else { int wa = kappe11(xi, cy, a, S_TEXT_W); kappe11(xi + wa + 12, cy, b, S_TEXT_W); }
            text(xi + kw2 + 12, gl11(FUSS11_Y, 44, fgr), 1, fgr, S_TEXT_W, tn[i].t); x += w + fab;
        }
    }
    hinweis_ueber = FUSS11_Y - 16;
    fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2;
    fuss11(NULL, 0, NULL);
    if (az_b(tv, "opt")) az_optionen(tv); else az_opt_lokal = -1;
}
/* ------------------------------------------------------------------ Bestätigen (schirm_bestaetigen aus den Daten) */
static uint32_t az_farbe_c(const char *c) { return az_ist(c, "r") ? N_ROT : az_ist(c, "y") ? N_GELB : az_ist(c, "g") ? N_GRUEN : az_ist(c, "d") ? N_GRAU : N_TEXT; }
static int az_hinweise(const cJSON *frage, b_hinweis *h, int max)   /* bestaetigen_hinweise - die Liste schickt der Hintergrund (frage.hinweise) */
{
    int n = 0; const cJSON *z;
    cJSON_ArrayForEach(z, az_o(frage, "hinweise")) {
        if (n >= max) break;
        const char *c = az_s(z, "c");
        h[n++] = (b_hinweis){ az_s(z, "t"), az_farbe_c(c[0] ? c : "d"), az_ist(c, "r") ? SYM_WARNUNG : SYM_INFO };
    }
    return n;
}
static int az_bleibt_karte(int x, int y, int w, const cJSON *bl, bool zeichnen)   /* bleibt_karte11 - die Punkte schickt der Hintergrund */
{
    const char *p[8]; int n = 0; const cJSON *q;
    cJSON_ArrayForEach(q, bl) { if (n < 8 && cJSON_IsString(q)) p[n++] = q->valuestring; }
    int sw = (w - 56 - 20) / 2, zh = 0;
    /* da_Chris86 16.12.2026: jede Spalte stapelt für sich - vorher standen die Punkte paarweise in Zeilen, ein zweizeiliger Punkt rechts
     * ("Jailbreak WebKit im Browser (möglich)") ließ links eine Lücke vor "Alles nicht Angehakte" */
    for (int c = 0; c < 2; c++) {
        int hs = 0;
        for (int i = c; i < n; i += 2) { int m = umbrechen(0, 26, p[i], sw - 38).n; if (m > 2) m = 2; if (m < 1) m = 1; hs += m * 32 + 12; }
        if (hs > zh) zh = hs;
    }
    int h = 24 + 44 + 16 + zh + 12;
    if (!zeichnen) return h;
    gruen11(x, y, w, h, 20);
    { int scx = x + 28 + 22, scy = y + 24 + 22; kreis(scx, scy, 26, farbmisch(S_GRUEN, S_HG, .22f)); ring(scx, scy, 25, 2, S_GRUEN); symbol(SYM_SCHILD_HAKEN, scx - 16, scy - 16, 32, S_GRUEN); }   /* 1.4 (PS5-Test 25.11.2026: Schild zu blass) */
    text(x + 28 + 44 + 16, gl11(y + 24, 44, 32), 3, 32, S_TEXT_W, T("Bleibt unangetastet", "Stays untouched"));
    for (int c = 0; c < 2; c++) {   /* jede Spalte für sich (siehe oben) */
        int yy = y + 24 + 44 + 16, sx = x + 28 + c * (sw + 20);
        for (int i = c; i < n; i += 2) {
            zeilen z = umbrechen(0, 26, p[i], sw - 38); if (z.n > 2) z.n = 2;
            symbol(SYM_HAKEN, sx, yy + (z.n > 1 ? 18 : 3), 26, S_GRUEN);
            for (int j = 0; j < z.n; j++) text(sx + 38, yy + 25 + j * 32, 0, 26, S_TEXT_W, z.z[j]);
            yy += (z.n > 1 ? z.n : 1) * 32 + 12;
        }
    }
    return h;
}
static int az_speicher_danach(int x, int y, int w, const cJSON *sd, bool zeichnen, int max_h)   /* speicher_danach11 - Zeilen vom Hintergrund */
{
    int n = cJSON_GetArraySize(sd);
    if (!n) return 0;
    int p = 66, h = 70 + n * p;
    if (max_h > 0 && h > max_h) { p = (max_h - 70) / n; if (p < 40) return 0; h = 70 + n * p; }
    if (!zeichnen) return h;
    karte11(x, y, w, h, 20);
    text_gesperrt(x + 24, y + 20 + 24, 1, 24, S_GRAU2, T("SPEICHER DANACH", "STORAGE AFTERWARDS"), .14f);
    {
        const char *l1 = T("bleibt", "stays"), *l2 = T("wird frei", "freed");
        int lx = x + w - 24 - textbreite(0, 24, l2); text(lx, y + 20 + 24, 0, 24, S_GRAU, l2); rund(lx - 24, y + 20 + 7, 16, 16, 4, S_TUERKIS);
        lx -= 24 + 20 + textbreite(0, 24, l1); text(lx, y + 20 + 24, 0, 24, S_GRAU, l1); rund(lx - 24, y + 20 + 7, 16, 16, 4, S_GRAU3);
    }
    int gn = p >= 52 ? 26 : 22, gr = p >= 52 ? 24 : 20, bh = p * 14 / 66 < 8 ? 8 : p * 14 / 66;
    for (int i = 0; i < n; i++) {
        const cJSON *z = cJSON_GetArrayItem(sd, i);
        int ry = y + 58 + i * p, ty = ry + 32 * p / 66;
        text(x + 24, ty, 1, gn, S_TEXT, az_s(z, "n"));
        const char *rt = az_s(z, "frei"), *pt = az_s(z, "plus");
        int pw = textbreite(1, gr, pt);
        text_rechts(x + w - 24 - pw, ty, 0, gr, S_TEXT2, rt);
        if (pt[0]) text(x + w - 24 - pw, ty, 1, gr, S_TUERKIS, pt);
        int bx = x + 24, bw = w - 48, by = ry + 44 * p / 66;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx, by, bw, bh, bh / 2, &sb); }
        double belegt = az_d(z, "belegt", 0), wf = az_d(z, "weg", 0);
        int b1 = (int)(belegt * bw + .5), b2 = (int)(wf * bw + .5); if (b2 < 4 && pt[0]) b2 = 4; if (b1 + b2 > bw) b1 = bw - b2;
        if (b1 > 0) rund(bx, by, b1 < bh ? bh : b1, bh, bh / 2, S_GRAU3);
        if (b2 > 0) rund(bx + b1, by, b2, bh, 3, S_TUERKIS);
    }
    return h;
}
static void az_best_tippen(const cJSON *tv, const cJSON *x, int rx, int rw, int kyb, int kh)   /* bestaetigen_tippen */
{
    const char *wort = T("LÖSCHEN", "DELETE"), *ein = az_s(x, "eingabe");
    bool passt = az_b(x, "passt"), getippt = ein[0] != 0;
    int df = az_n(tv, "df", 0);
    bool fz = df == 1, ff = df == 0, fl = df == 2;
    int fh = 96, fy = kyb - 16 - fh, zw = 360;
    if (ff) fokus11(rx, fy, rw, fh, 18, 2);
    else { flaeche f = F_FELD11(); if (passt) { f.rand = S_GRUEN; f.rand_oben = f.rand_unten = .8f; } else if (getippt) { f.rand = S_GOLD; f.rand_oben = f.rand_unten = .8f; } flaeche_zeichnen(rx, fy, rw, fh, 18, &f); }
    {
        const char *kt = az_b(x, "tast") ? T("Tastatur ist offen …", "Keyboard is open ...") : T("✕ = Tastatur öffnen", "✕ = open keyboard");
        text(rx + 28, fy + 36, 0, 24, ff ? S_TEXT2 : S_GRAU2, kt);
        if (getippt) text_passend(rx + 28, fy + 78, 1, 30, 24, passt ? S_GRUEN : S_GOLD, ein, rw - 56 - 40);
        else text(rx + 28, fy + 78, 1, 30, S_GRAU, VERB(fa, T("", "Type "), wort, T(" eintippen", "")));
        if (passt) symbol(SYM_HAKEN, rx + rw - 28 - 30, fy + fh / 2 - 15, 30, S_GRUEN);
    }
    zurueck_knopf11(rx, kyb, zw, kh, fz);
    halte_karte11(rx + zw + 16, kyb, rw - zw - 16, kh, fl, passt, T("Löschen", "Delete"),
                  passt ? T("✕ löscht alles hier Gezeigte", "✕ deletes everything shown here") : VERB(fa, T("erst ", "type "), wort, T(" eintippen", " first")), 0.f);
    const char *unten = getippt && !passt ? VERB(fa, T("Das ist nicht ", "That is not "), wort, T(" – bitte genau so eintippen, in Großbuchstaben.", " – please type it exactly like this, in capital letters."))
                      : passt ? T("Bis jetzt wurde nichts gelöscht. ✕ auf „Löschen“ löscht alles Gezeigte endgültig.", "Nothing has been deleted yet. ✕ on 'Delete' deletes everything shown for good.")
                      : VERB(fa, T("Bis jetzt wurde nichts gelöscht. ", "Nothing has been deleted yet. Type "), wort, T(" eintippen, dann „Löschen“.", ", then 'Delete'."));
    text_passend(rx + 4, fy - 14, 0, 24, 20, getippt && !passt ? S_GOLD : S_GRAU, unten, rw - 8);
    fussknopf kn[4] = { { KN_X, ff ? T("Tastatur öffnen", "Open keyboard") : fl ? T("Löschen", "Delete") : T("Zurück zur Auswahl", "Back to selection"), false },
                        { KN_O, T("Zurück zur Auswahl", "Back to selection"), false }, { KN_LINKSRECHTS, T("wechseln", "switch"), false },
                        { KN_TOUCH, T("Backup", "Backup"), false } };   /* NEU 1.9: vorher sichern - die Auswahl bleibt */
    hinweis_ueber = fy - 50;
    fuss11(kn, 4, NULL);
}
static void az_schirm_best(const cJSON *tv)   /* wie schirm_bestaetigen */
{
    const cJSON *x = az_o(tv, "best"), *frage = az_o(AZ, "frage");
    hintergrund11();
    kopf_neu11(3, NULL);
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = (BREITE - 2 * R11_X - 24) / 2, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    bool tippen = az_b(x, "tippen");
    karte11(lx, y0, lw, unten - y0, 20);
    {
        const char *gt = az_s(x, "gt");
        int gw = gt[0] ? textbreite(3, 52, gt) : 0;
        text_passend(lx + 32, y0 + 32 + 46, 3, 44, 30, S_TEXT_W, az_s(x, "titel"), lw - 64 - gw - 16);
        if (gt[0]) text_rechts(lx + lw - 32, y0 + 32 + 48, 3, 52, S_TEXT_W, gt);
    }
    /* 1.4: wie schirm_bestaetigen (1.3 FIX 20.11.2026): erst die rechte Spalte ausmessen - ist zwischen "Speicher danach" und der
     * Halte-Karte Platz, stehen die Hinweise rechts; sonst links unten, höchstens so hoch, dass alle Gruppen passen; Kurzform je Gruppe */
    b_hinweis hw[16]; int nh = az_hinweise(frage, hw, 16);
    int ry = y0 + az_bleibt_karte(rx, y0, rw, az_o(x, "bleibt"), false) + 24;
    int kh = 112, kyb = unten - kh;
    int grenze = unten - 112 - (tippen ? 16 + 96 + 44 : 24), sh = az_speicher_danach(rx, ry, rw, az_o(x, "sd"), false, grenze - ry);
    int ry_hw = ry + (sh ? sh + 24 : 0), r_frei = grenze - ry_hw;
    int r_inh = nh ? hinweise_zeichnen(0, 0, rw - 64, hw, nh, false) : 0;
    bool hw_rechts = nh && r_frei >= 64 + 90;
    int hb = lw - 64, hinh = 0;
    int gy0 = y0 + 32 + 66 + 16, gy1 = unten - 32;
    const cJSON *ga = az_o(x, "g"); int ng = cJSON_GetArraySize(ga); if (ng > 8) ng = 8;
    int zh = 62, zg = 12, fest = 0, mindest = 0;
    for (int i = 0; i < ng; i++) { fest += 16 + 28 + 12 + 16; mindest += 16 + 28 + 12 + 34 + 16; }
    if (ng > 1) mindest += (ng - 1) * 16;
    if (nh && !hw_rechts) {
        hinh = hinweise_zeichnen(0, 0, hb - 12, hw, nh, false);
        if (hinh > 220) hinh = 220;
        int luft = gy1 - gy0 - mindest - 20;
        if (hinh > luft) hinh = luft < 66 ? 66 : luft;
        gy1 -= hinh + 20;
        hinweise_box(lx + 32 + 4, unten - 32 - hinh, hb - 12, hinh, hw, nh);
    }
    if (ng == 0) text(lx + 32, gy0 + 40, 0, 24, S_GRAU2, T("Nichts ausgewählt.", "Nothing selected."));
    else if (mindest > gy1 - gy0) {   /* Kurzform: je Gruppe eine Zeile mit Anzahl */
        int kz = 56, kg = 10, yy = gy0;
        if (ng * kz + (ng - 1) * kg > gy1 - gy0) { kz = (gy1 - gy0 - (ng - 1) * kg) / ng; if (kz < 40) kz = 40; }
        for (int i = 0; i < ng; i++) {
            const cJSON *g = cJSON_GetArrayItem(ga, i); int an = az_n(g, "anz", 0);
            flaeche fl = { false, V1(0xFFFFFF, .045f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, kz, 14, &fl);
            text_gesperrt(lx + 32 + 24, gl11(yy, kz, 24), 1, 24, az_n(g, "k", 0) == 7 ? S_GOLD : S_GRAU2, az_s(g, "n"), .14f);
            text_rechts(lx + lw - 32 - 24, gl11(yy, kz, 24), 0, 24, S_TEXT_W, VERB(fa, a_fmt(fa, "%d", an), EINTRAEGE(an)));
            yy += kz + kg;
        }
    }
    else {
        int zeig[8] = { 0 }, gn[8] = { 0 }, ge[8] = { 0 }, platz = gy1 - gy0 - (ng - 1) * 16;
        for (int i = 0; i < ng; i++) { const cJSON *g = cJSON_GetArrayItem(ga, i); gn[i] = az_n(g, "anz", 0); ge[i] = cJSON_GetArraySize(az_o(g, "e")); }
        bool mehr = true;
        while (mehr) {
            mehr = false;
            for (int i = 0; i < ng; i++) {
                if (zeig[i] >= gn[i] || zeig[i] >= ge[i]) continue;
                int h = fest; for (int j = 0; j < ng; j++) { int z = zeig[j] + (j == i ? 1 : 0); h += z * (zh + zg) - (z ? zg : 0) + (z < gn[j] ? 34 : 0); }
                if (h <= platz) { zeig[i]++; mehr = true; }
            }
        }
        int yy = gy0;
        for (int i = 0; i < ng; i++) {
            const cJSON *g = cJSON_GetArrayItem(ga, i), *es = az_o(g, "e");
            int z = zeig[i], gh = 16 + 28 + 12 + z * (zh + zg) - (z ? zg : 0) + (z < gn[i] ? 34 : 0) + 16;
            flaeche fl = { false, V1(0xFFFFFF, .045f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, gh, 16, &fl);
            text_gesperrt(lx + 32 + 24, yy + 16 + 22, 1, 24, az_n(g, "k", 0) == 7 ? S_GOLD : S_GRAU2, az_s(g, "n"), .14f);
            int ry2 = yy + 16 + 28 + 12;
            for (int j = 0; j < z; j++) {
                const cJSON *e = cJSON_GetArrayItem(es, j);
                const char *nm = az_s(e, "n"), *gr = az_s(e, "g"), *u = az_s(e, "u");
                int k = az_n(e, "k", 0), gw = textbreite(1, 26, gr), tx = lx + 32 + 24 + 48 + 16, tb = lx + lw - 32 - 24 - gw - 16 - tx;
                bild_kachel11(lx + 32 + 24, ry2 + (zh - 48) / 2, 48, 11, az_bild_e(az_s(e, "i")), k, nm, 1.f);
                text_passend(tx, ry2 + 26, 1, 28, 20, S_TEXT_W, nm, tb);
                text_passend(tx, ry2 + 56, 0, 24, 15, az_b(e, "rot") ? 0xFFB4AE : S_GRAU, u, tb);
                text_rechts(lx + lw - 32 - 24, ry2 + zh / 2 + 10, 1, 26, S_TEXT_W, gr);
                ry2 += zh + zg;
            }
            if (z < gn[i]) text(lx + 32 + 24, ry2 + 22 - (z ? zg : 0), 0, 24, S_GRAU, z ? a_fmt(fa, T("und %d weitere", "and %d more"), gn[i] - z) : VERB(fa, a_fmt(fa, "%d", gn[i]), EINTRAEGE(gn[i])));   /* 30.12.2026: passt keine Zeile, steht die Anzahl da - "und 50 weitere" allein war verwirrend */
            yy += gh + 16;
        }
    }
    az_bleibt_karte(rx, y0, rw, az_o(x, "bleibt"), true);
    if (sh) az_speicher_danach(rx, ry, rw, az_o(x, "sd"), true, grenze - ry);
    if (hw_rechts) {
        int hh = r_inh < r_frei - 64 ? r_inh : r_frei - 64;
        karte11(rx, ry_hw, rw, hh + 64, 20);
        hinweise_box(rx + 32, ry_hw + 32, rw - 64, hh, hw, nh);
    }
    if (tippen) { az_best_tippen(tv, x, rx, rw, kyb, kh); return; }
    float anteil = az_x_seit ? (float)(SDL_GetTicks() - az_x_seit) / (float)HALTEN_MS : 0.f; if (anteil > 1.f) anteil = 1.f;
    halte_karte_entwurf(rx, kyb, rw, kh, anteil, false, T("2 Sekunden gedrückt halten", "Hold for 2 seconds"), T("zum Löschen – loslassen bricht ab", "to delete – releasing cancels"));
    fussknopf kn[3] = { { KN_X, T("Halten: Löschen", "Hold: Delete"), false }, { KN_O, T("Zurück zur Auswahl", "Back to selection"), false },
                        { KN_TOUCH, T("Backup", "Backup"), false } };   /* NEU 1.9: vorher sichern - die Auswahl bleibt */
    hinweis_ueber = kyb - 16;
    fuss11(kn, 3, NULL);
}
/* 1.9 (Umbau 19.12.2026): Seite "Sichern & Wiederherstellen" aus dem Zustand des Hintergrunds - dieselbe Zeichnung wie die ELF (rueckwahl_zeichnen) */
static void az_sicherung(const cJSON *tv)
{
    const cJSON *o = az_o(tv, "sp"), *e; if (!o) return;
    bilder_neu = 0;   /* NEU 2.0: wie schirm_liste - je Bild bis 2 neue Bilder (PC-Vorschau), sonst blieben Vorschaubilder leer */
    rw_sicht v; memset(&v, 0, sizeof v); rw_zeile z[RW_SICHT]; memset(z, 0, sizeof z); int i = 0;
    v.tab = az_n(o, "tab", 0); v.status = az_s(o, "st"); if (v.status && !v.status[0]) v.status = NULL; v.status_gold = az_b(o, "sg");
    v.laden = az_b(o, "laden"); v.lade_t = az_s(o, "lt"); v.lade_p = az_n(o, "lp", -1); v.leer_t = az_s(o, "leer");
    cJSON_ArrayForEach(e, az_o(o, "ber")) { if (i >= RW_BER) break; v.ber[i] = az_s(e, "n"); v.ber_an[i] = az_n(e, "an", 0); v.ber_k[i] = az_n(e, "k", 5); v.ber_n[i] = az_n(e, "z", 0); i++; }
    v.info = az_s(o, "inf"); v.blk_n = az_n(o, "bn", 0); v.blk_a = az_n(o, "ba", 0); v.blk_b = az_n(o, "bb", 0); v.teile = az_n(o, "tl", 0);   /* 20.12.2026 */
    {   const cJSON *k = az_o(o, "ka"), *a;
        if (k) {
            v.k_titel = az_s(k, "t"); v.k_unter = az_s(k, "u"); v.k_bild = az_s(k, "i"); if (v.k_bild && !v.k_bild[0]) v.k_bild = NULL; v.k_kat = az_n(k, "kat", 5);
            v.k_art = az_n(k, "art", 0); v.k_st = az_s(k, "st"); if (v.k_st && !v.k_st[0]) v.k_st = NULL;
            v.k_auft = az_s(k, "auf"); if (!v.k_auft[0]) v.k_auft = NULL;   /* NEU 2.0 (h3): Aufteilung je Bereich in der Info-Karte */
            v.k_sym = az_n(k, "sym", 0) != 0;   /* NEU 2.0 (22:43): ohne Bild das Bereichssymbol (fd_sicherung "ka.sym", rw_infokarte) */
            /* NEU 2.0 (Spez Liste, t2): Info-Karte - Größe, Herkunft, Kennung, markierter Teil, Aufnahme groß (fd_sicherung "ka") */
            #define AZ_KS(f_, k_) do { v.f_ = az_s(k, k_); if (!v.f_[0]) v.f_ = NULL; } while (0)
            AZ_KS(k_gr, "gr"); AZ_KS(k_herkunft, "hk"); AZ_KS(k_ken, "kn"); AZ_KS(k_teil, "tt"); AZ_KS(k_aufn, "au");
            #undef AZ_KS
            cJSON_ArrayForEach(a, az_o(k, "ab")) { if (v.k_n >= RW_KASTEN) break; v.k_f[v.k_n] = az_s(a, "f"); v.k_t[v.k_n] = az_s(a, "t"); v.k_n++; }
        } }
    v.bn = i; v.bi = az_n(o, "bi", 0); v.f = az_n(o, "f", 0); v.top = az_n(o, "top", 0); v.ges = az_n(o, "ges", 0); v.an = az_n(o, "an", 0);
    v.knopf = az_s(o, "kn"); if (v.knopf && !v.knopf[0]) v.knopf = NULL;
    v.quadrat = az_s(o, "qt"); if (v.quadrat && !v.quadrat[0]) v.quadrat = NULL;
    rw_kachel kz[RW_KN]; memset(kz, 0, sizeof kz);
    {   /* NEU 2.0 (N6): Kachel-Aufbau wie die ELF (fern_tv.h fd_sicherung "kac": e Ebene, sp Spalten, ges/top/fok, z = gezeigte Kacheln) -
         * ohne das blieb die Mitte der Seite in der TV-App leer */
        const cJSON *kc = az_o(o, "kac"), *q;
        if (kc) {
            v.kacheln = true; v.k_ebene = az_n(kc, "e", 0); v.k_spalten = az_n(kc, "sp", 8); v.k_ges = az_n(kc, "ges", 0); v.k_top = az_n(kc, "top", 0);
            v.k_fok = az_n(kc, "fok", 0); v.k_auf = az_b(kc, "auf"); v.k_seite = az_s(kc, "seite"); if (!v.k_seite[0]) v.k_seite = NULL;
            cJSON_ArrayForEach(q, az_o(kc, "z")) {
                if (v.kn >= RW_KN) break;
                rw_kachel *w = &kz[v.kn++];
                w->t = az_s(q, "t"); w->bild = az_s(q, "i"); if (!w->bild[0]) w->bild = NULL; w->gr = az_s(q, "g"); if (!w->gr[0]) w->gr = NULL;
                w->unter = az_s(q, "u"); if (!w->unter[0]) w->unter = NULL;
                w->kat = az_n(q, "k", 5); w->haken = az_n(q, "h", 0); w->art = az_n(q, "a", 0); w->zu = az_n(q, "zu", 0); w->uf = (uint32_t)az_d(q, "uf", S_GRAU);
                w->aufn = az_s(q, "au"); if (!w->aufn[0]) w->aufn = NULL;   /* NEU t2: Aufnahme (Raster 16:9) */
                w->gesp = az_n(q, "gs", 0);   /* NEU 2.0 (h3): nicht anhakbar - Schloss statt Haken */
            }
            {   /* NEU t2: Bilderstreifen unter der Aufnahmen-Zeile (st = Kennungen, sti = Eintrag) */
                const cJSON *sx; cJSON_ArrayForEach(sx, az_o(kc, "st")) { if (v.st_n >= RW_STREIFEN) break; if (cJSON_IsString(sx)) v.st_id[v.st_n++] = sx->valuestring; }
                v.st_i = az_n(kc, "sti", -1);
            }
            v.kz = kz;
        }
    }
    i = 0;
    cJSON_ArrayForEach(e, az_o(o, "z")) {
        if (i >= RW_SICHT) break;
        z[i].t = az_s(e, "t"); z[i].zu = az_n(e, "zu", 0); z[i].haken = az_n(e, "h", 0); z[i].kopf = az_b(e, "k"); z[i].teil = az_b(e, "p");
        z[i].kat = az_n(e, "kat", 5); z[i].bild = az_s(e, "i"); if (z[i].bild && !z[i].bild[0]) z[i].bild = NULL;
        z[i].r = az_s(e, "r"); if (z[i].r && !z[i].r[0]) z[i].r = NULL;
        z[i].unter = az_s(e, "u"); if (z[i].unter && !z[i].unter[0]) z[i].unter = NULL; z[i].gr = az_s(e, "g"); if (z[i].gr && !z[i].gr[0]) z[i].gr = NULL;
        i++;
    }
    v.z = z; v.n = i;
    rueckwahl_zeichnen(&v);
}
/* NEU 1.9 (19.12.2026): Seite "Wird gesichert/zurückgeholt" aus dem Zustand des Hintergrunds - dieselbe Zeichnung wie die ELF */
static void az_schirm_sichern(const cJSON *tv)
{
    const cJSON *o = az_o(tv, "sl"), *e; if (!o) return;
    sl_sicht v; memset(&v, 0, sizeof v);
    v.art = az_n(o, "art", 1); v.phase = az_n(o, "ph", 1); v.ab = az_b(o, "ab"); v.abbr = az_b(o, "abbr"); v.pz = (float)az_d(o, "pz", 0);
#define SLS(k, w) do { w = az_s(o, k); if (w && !w[0]) w = NULL; } while (0)
    SLS("gb", v.gb); SLS("gb2", v.gb2); SLS("r", v.rate); SLS("rd", v.rate_d); SLS("rz", v.rest_z); SLS("rg", v.rest_gb); SLS("ei", v.ein); SLS("pr", v.pruef); SLS("ka", v.kopf_ab); SLS("sek", v.sek);
    SLS("zi", v.ziel); SLS("fj", v.frei_jetzt); SLS("fd", v.frei_danach);
#undef SLS
    cJSON_ArrayForEach(e, az_o(o, "g")) { if (v.gn >= SL_GRAF) break; v.graf[v.gn++] = cJSON_IsNumber(e) ? (float)e->valuedouble : 0; }
    cJSON_ArrayForEach(e, az_o(o, "z")) {
        if (v.zn >= SL_ZEILEN) break;
        sl_zeile *r = &v.z[v.zn++];
        r->name = az_s(e, "n"); r->unter = az_s(e, "u"); r->bild = az_s(e, "i"); if (r->bild && !r->bild[0]) r->bild = NULL;
        r->kat = az_n(e, "k", 5); r->zu = az_n(e, "zu", 0); r->anteil = (float)az_d(e, "a", 0);
    }
    /* NEU 2.0 (Konsole .43 26.12.2026: die wartende Zeile zeigte Buchstaben, bis sie lief): die Bilder der nächsten Einträge vorab holen - wie in der
     * Liste (kb_warm); 1.9 hatte sie aus der Übersicht noch im Dauerspeicher */
#if defined(ANZEIGE) && defined(PS5_APP)
    cJSON_ArrayForEach(e, az_o(o, "vi")) if (cJSON_IsString(e)) kb_warm(e->valuestring);
#endif
    sichern_lauf_zeichnen(&v);
    {   static Uint32 t = 0; Uint32 j = SDL_GetTicks();   /* NEU 1.9 (.102 22:50): die App ist ein Titel - sie hält die PS5 mit wach */
        if (!t || j - t >= 15000) { t = j ? j : 1; plattform_wach_halten("App"); } }
}
/* ------------------------------------------------------------------ Frage und Fehler (schirm_frage aus den Daten) */
static void az_schirm_frage(const cJSON *tv)
{
    const cJSON *q = az_o(AZ, "frage");
    hintergrund11();
    bool such = az_b(tv, "such");
    bool dein = az_b(q, "deinst");   /* NEU 1.4 */
    bool si_auf = az_b(q, "si_auf");   /* NEU 1.9 */
    if (!such) seite11_titel = dein ? T("Deinstallieren", "Uninstall") : si_auf ? T("Sichern & Wiederherstellen", "Back up & restore") : T("Rückfrage", "Question");
    kopf_neu11(dein || si_auf ? 0 : such ? 1 : 3, NULL);
    const char *titel = az_s(q, "titel"), *txt = az_s(q, "text"), *si = az_s(q, "sicher"), *ge = az_s(q, "gef");   /* Fehler-Titel schon umgestellt (fd_zustand_json) */
    bool einzeln = az_ist(az_s(q, "art"), "fehler"), info = einzeln && az_b(q, "info"), info_ok = info && az_b(q, "info_ok");   /* NEU 1.9 */
    bool fehler = einzeln && !info;
    bool warnung = fehler || (info && !info_ok) || strstr(txt, "!!!") || txt_beginnt(txt, T("ACHTUNG", "WARNING"));
    uint32_t sf = fehler ? N_ROT : warnung ? S_GOLD : S_TUERKIS;
    int y0 = R11_O + 50 + 24;
    leuchten(R11_X, y0, 76, 76, 38, 24, sf, .3f); kreis(R11_X + 38, y0 + 38, 38, farbmisch(sf, S_HG, .18f)); ring(R11_X + 38, y0 + 38, 37, 2, sf);
    symbol(warnung ? SYM_WARNUNG : SYM_INFO, R11_X + 38 - 19, y0 + 38 - 19, 38, sf);
    text_passend(R11_X + 76 + 28, y0 + 38 + 18, 3, 48, 32, S_TEXT_W, titel, BREITE - 2 * R11_X - 104);
    int kx = R11_X, ky = y0 + 76 + 28, kw = BREITE - 2 * R11_X, kh = 500, pad = 36;
    fz_zeile *z = a_hole(fa, sizeof(fz_zeile) * 600);
    int n = frage_zeilen(z, 600, txt, kw - 2 * pad - 24, si, ge), ges = 0;
    for (int i = 0; i < n; i++) ges += z[i].h;
    /* NEU 1.4 (da_Chris86 25.11.2026: oben Text, darunter ein halb leerer Kasten): die Karte nur so hoch wie der Text, ruhig wie die Optionen */
    if (ges + 2 * pad < kh) { kh = ges + 2 * pad; if (kh < 200) kh = 200; }
    int sichtbar = kh - 2 * pad + 10;
    karte11_ruhig(kx, ky, kw, kh, 20);
    int max_start = n; { int h = 0; while (max_start > 0 && h + z[max_start - 1].h <= sichtbar) h += z[--max_start].h; }
    int sc = az_n(tv, "dsc", 0); if (sc > max_start) sc = max_start; if (sc < 0) sc = 0;   /* der Hintergrund begrenzt genauso */
    clip_y0 = ky + 6; clip_y1 = ky + kh - 6;
    int yy = ky + pad + 22;
    for (int i = sc; i < n && yy - 28 < ky + kh; i++) { if (z[i].t[0]) text(kx + pad + z[i].x, yy, z[i].f, z[i].gr, z[i].farbe, z[i].t); yy += z[i].h; }
    clip_y0 = 0; clip_y1 = 1 << 30;
    bool mehr = ges > sichtbar;
    if (mehr) {
        int bh = kh - 48, sh = bh * sichtbar / ges, sy = ky + 24 + (max_start > 0 ? (bh - sh) * sc / max_start : 0);
        rund(kx + kw - 20, ky + 24, 6, bh, 3, farbmisch(N_LINIE, N_KARTE, .5f)); rund(kx + kw - 20, sy, 6, sh, 3, N_GRAU2);
        if (sc < max_start) { symbol(SYM_RUNTER, kx + kw / 2 - 14, ky + kh - 34, 28, S_GRAU2); }
    }
    int byy = ky + kh + 32, bh = 92, df = az_n(tv, "df", 0);
    if (einzeln) knopf_breit((BREITE - 520) / 2, byy, 520, bh, true, true, KN_X, "OK");
    else {
        int bw = (kw - 24) / 2;
        bool fs = df == 0, fg = df == 1;
        knopf_breit(kx, byy, bw, bh, fs, fs, KN_O, si);
        int xg = kx + bw + 24;
        if (az_b(q, "neutral")) knopf_breit(xg, byy, bw, bh, fg, fg, KN_X, ge);   /* NEU 1.9: zwei gleichwertige Wege (Sichern) - wie der erste Knopf */
        else {
            if (fg) { leuchten(xg, byy, bw, bh, 14, 20, N_ROT, .4f); flaeche f = { false, V2(160, 0xC8423E, .75f, 0x6E1E1C, .8f), 0xFF8A85, 1, 1, 2, .2f, 0xFFC4C0 }; flaeche_zeichnen(xg, byy, bw, bh, 14, &f); }
            else { flaeche f = { false, V2(160, 0x5A1E1C, .5f, 0x2A0D0D, .55f), N_ROT, .6f, .6f, 1, 0, 0 }; flaeche_zeichnen(xg, byy, bw, bh, 14, &f); }
            int tg = 28; while (tg > 20 && textbreite(3, tg, ge) > bw - 42 - 56) tg--;   /* Prüfung 790 P3-4: mittig auch in kleinerer Schrift */
            int tw = textbreite(3, tg, ge), gx = xg + (bw - (42 + 16 + tw)) / 2; if (gx < xg + 20) gx = xg + 20;
            knopf11(KN_X, gx, byy + bh / 2, S_TEXT_W); text_passend(gx + 42 + 16, gl11(byy, bh, tg), 3, tg, 20, S_TEXT_W, ge, bw - 42 - 56);
        }
    }
    fussknopf kn[5]; int nk = 0;
    if (einzeln) kn[nk++] = (fussknopf){ KN_X, "OK", false };   /* 1.9 */
    else {
        kn[nk++] = (fussknopf){ KN_LINKSRECHTS, T("Knopf wählen", "Choose button"), false };
        kn[nk++] = (fussknopf){ KN_X, T("drücken", "Press"), false };
        kn[nk++] = (fussknopf){ KN_O, si[0] ? kuerzen_still(1, 22, si, 460) : T("Abbrechen", "Cancel"), false };   /* 1.4: statt "sicherer Knopf" der Name des Knopfs */
    }
    if (mehr) kn[nk++] = (fussknopf){ KN_HOCHRUNTER, T("weiterlesen", "Read more"), false };
    kn[nk++] = (fussknopf){ KN_OPT, T("Protokoll", "Log"), true };
    hinweis_ueber = byy - 16;
    fuss11(kn, nk, NULL);
}
/* ------------------------------------------------------------------ Einen Moment / Wird gelöscht / Fertig (aus den Daten) */
static void az_schirm_arbeit(const cJSON *tv)   /* wie schirm_arbeit */
{
    const cJSON *x = az_o(tv, "ar");
    hintergrund11();
    bool suchen = az_b(x, "suchen"), ab = az_b(x, "ab"), nl = az_b(x, "nl");
    int si = az_n(x, "si", 0);   /* NEU 1.9 (UI 19.12.) */
    kopf_neu11(suchen ? 1 : 3, NULL);
    const char *st = az_s(x, "st"); double p = az_d(x, "p", 0); bool unb = az_b(x, "unb");
    if (!unb && st[0]) p = weich(0, p < 0 ? 0 : p > 100 ? 100 : p);   /* NEU 1.4: weich nachlaufen wie die ELF */
    int bw = BREITE - 2 * RAND_X, y = 280;
    const char *titel = ab ? T("Wird abgebrochen …", "Cancelling …") : nl ? T("Schaue nach, was übrig ist …", "Checking what is left …") : suchen ? T("Schaue nach …", "Scanning …")
                      : txt_beginnt(st, T("Zähle", "Only counting")) ? T("Zähle die Größe …", "Counting the size …") : si_arbeit_titel(si) ? si_arbeit_titel(si) : T("Einen Moment …", "One moment …");
    text(RAND_X, y, 1, 48, N_TEXT, titel);
    int sek = az_arbeit_seit ? (int)((SDL_GetTicks() - az_arbeit_seit) / 1000) : 0;
    text_rechts(BREITE - RAND_X, y - 44, 0, 24, N_GRAU2, T("Läuft seit", "Running for"));
    text_rechts(BREITE - RAND_X, y, 1, 40, N_TEXT, a_fmt(fa, "%d:%02d", sek / 60, sek % 60));
    int ry = y + 64, pz = (int)(p + .5); if (pz < 0) pz = 0; if (pz > 100) pz = 100;
    bool mit_pz = !unb && pz > 0 && st[0];
    text_passend(RAND_X, ry, 1, 28, 22, N_TEXT2, st[0] ? st : T("Wird vorbereitet …", "Preparing …"), bw - (mit_pz ? 120 : 0));
    if (mit_pz) text_rechts(BREITE - RAND_X, ry, 1, 28, N_GRAU, a_fmt(fa, "%d %%", pz));
    int by = ry + 14;
    rund(RAND_X, by, bw, 16, 8, 0x1B2638);
    if (!mit_pz) { int w = 320, pos = (int)(SDL_GetTicks() / 3 % (Uint32)(bw + w)) - w, a = pos < 0 ? 0 : pos, b = pos + w > bw ? bw : pos + w; if (b > a) rund(RAND_X + a, by, b - a, 16, 8, N_BLAU); }
    else { int w = bw * pz / 100; rund(RAND_X, by, w < 16 ? 16 : w, 16, 8, N_BLAU); }
    int iy = by + 16 + 64;   /* 1.9 (20.12.2026): kein Kasten mit Protokollzeilen während der Arbeit */
    symbol(SYM_SCHLOSS, RAND_X, iy - 20, 24, N_GRAU2);
    text(RAND_X + 36, iy, 0, 24, N_GRAU, nl ? T("Das Löschen ist fertig – jetzt wird nur noch nachgeschaut.", "Deleting is done – now it only checks what is left.") : suchen ? T("Nur lesen – es wird nichts verändert.", "Read only – nothing is changed.")
                                    : si_arbeit_unten(si) ? si_arbeit_unten(si) : T("Es wird noch nichts gelöscht – vorher kommt immer die Abschlussfrage.", "Nothing is deleted yet – the final question always comes first."));
    fussknopf kn[2]; int nk = 0;
    if (az_b(x, "abbr") && !ab) kn[nk++] = (fussknopf){ KN_O, si ? T("Abbrechen", "Cancel") : T("Abbrechen (es wird nichts gelöscht)", "Cancel (nothing is deleted)"), false };
    fuss11(kn, nk, NULL);
}
static void az_schirm_loeschen(const cJSON *tv)   /* wie schirm_loeschen */
{
    const cJSON *x = az_o(tv, "lo"), *zs = az_o(x, "z");
    hintergrund11();
    bool sim = az_b(x, "sim");
    seite11_titel = sim ? T("Simulation läuft", "Simulation running") : T("Wird gelöscht", "Deleting");
    kopf_neu11(3, NULL);
    double p = az_d(tv, "p", 0); bool unb = az_b(tv, "unb");
    int nr = az_n(x, "nr", 0), n = az_n(x, "n", 0), lz_an = cJSON_GetArraySize(zs);
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = 720, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    karte11(lx, y0, lw, unten - y0, 20);
    {
        double ges = (!unb && p >= 100) ? 100 : n > 0 && nr > 0 ? (nr - 1) * 100.0 / n : unb ? 0 : p;
        if (nr > 0) ges = weich(1, ges < 0 ? 0 : ges > 100 ? 100 : ges);   /* NEU 1.4: weich nachlaufen wie die ELF */
        int cx = lx + lw / 2, cy = y0 + (unten - y0) / 2 - 80, pz = (int)(ges + .5); if (pz < 0) pz = 0; if (pz > 100) pz = 100;
        leuchten(cx - 190, cy - 190, 380, 380, 190, 60, S_TUERKIS, .25f);
        kreis(cx, cy, 190, 0x2A3644);
        if (nr == 0) ring_teil(cx, cy, 177.5f, 25, 1.f, 0x2A3644);
        else ring_teil(cx, cy, 177.5f, 25, pz / 100.f, S_TUERKIS);
        kreis(cx, cy, 165, 0x161E28);
        text_mitte(cx, cy + 30, 3, 96, S_TEXT_W, nr == 0 ? "…" : a_fmt(fa, "%d %%", pz));
        text_mitte(cx, cy + 78, 0, 28, S_GRAU, nr > 0 ? a_fmt(fa, T("%d von %d Schritten", "%d of %d steps"), nr, n) : T("wird vorbereitet …", "preparing …"));
        const cJSON *le = lz_an > 0 ? cJSON_GetArrayItem(zs, lz_an - 1) : NULL;
        const char *jetzt = le && az_n(le, "z", 1) == 0 ? az_s(le, "n") : "";
        if (jetzt[0]) {
            int dy = lz_mitte(cx, cy + 190 + 32 + 40, jetzt, az_s(le, "t"), lw - 80);   /* NEU 1.6: wie schirm_loeschen */
            const char *sw = az_s(x, "w");   /* NEU 1.4: wartet auf Sony (fern_tv.h) */
            long sek = az_n(le, "s", -1);
            text_mitte_passend(cx, cy + 190 + 32 + 40 + 40 + dy, 0, 26, 20, sw[0] ? S_GOLD_T : S_GRAU, sw[0] ? sw : lz_hinweis(sim, sek), lw - 80);
            const char *h2 = sw[0] ? NULL : lz_hinweis2(sek, az_n(le, "d", 0));
            if (h2) text_mitte_passend(cx, cy + 190 + 32 + 40 + 76 + dy, 0, 24, 17, S_GRAU2, h2, lw - 80);
        }
        frei_balken11(lx + 40, unten - 40 - 26, lw - 80, sim, (long long)az_d(x, "fr", 0), (long long)az_d(x, "fg", -1));   /* NEU 2.0 (Effekt 3) */
    }
    karte11(rx, y0, rw, unten - y0, 20);
    text_gesperrt(rx + 32, y0 + 32 + 22, 1, 24, S_GRAU2, T("ABLAUF", "PROGRESS"), .14f);
    int rest = n - nr; if (rest < 0) rest = 0;
    int zeilen_n = lz_an + (rest > 0 ? 1 : 0), zy = y0 + 32 + 22 + 24, zh = 90;
    for (int i = 0; i < zeilen_n; i++) {
        const cJSON *e = i < lz_an ? cJSON_GetArrayItem(zs, i) : NULL;
        int zu = az_n(e, "z", 0);
        bool wartet = i >= lz_an, laeuft = !wartet && zu == 0;
        int xx = rx + 32, w = rw - 64, cy = zy + zh / 2;
        if (!wartet) fertig_leuchten11(xx, zy, w, zh, zu, az_n(e, "fm", -1));   /* NEU 2.0 (Effekt 3) */
        if (laeuft) fokus11(xx, zy, w, zh, 16, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(xx, zy, w, zh, 16, &f); }
        int sx = xx + 20 + 19;
        bool bild = !wartet && az_b(e, "h");
        if (bild) {
            int bs = 60, bx = xx + 20, by = cy - bs / 2;
            bild_kachel11(bx, by, bs, 14, az_bild_e(az_s(e, "i")), az_n(e, "k", 0), az_s(e, "n"), 1.f);
            int ex = bx + bs - 4, ey = by + bs - 4;
            kreis(ex, ey, 15, 0x0E1622);
            if (laeuft) { ring(ex, ey, 11, 3, 0x13233A); ring_teil(ex, ey, 11, 3, .75f, S_TUERKIS); }
            else { kreis(ex, ey, 12, zu == 1 ? S_GRUEN : zu == 2 ? N_ROT : S_GRAU2); symbol(zu == 1 ? SYM_HAKEN : zu == 2 ? SYM_WARNUNG : SYM_INFO, ex - 8, ey - 8, 16, 0x06261C); }
            sx = bx + bs - 19;
        }
        else if (wartet) ring(sx, cy, 17.5f, 3, 0x3B4A63);
        else if (laeuft) { ring(sx, cy, 17, 4, 0x13233A); ring_teil(sx, cy, 17, 4, .75f, S_TUERKIS); }
        else {
            uint32_t f = zu == 1 ? S_GRUEN : zu == 2 ? N_ROT : S_GRAU2;
            kreis(sx, cy, 19, f); symbol(zu == 1 ? SYM_HAKEN : zu == 2 ? SYM_WARNUNG : SYM_INFO, sx - 13, cy - 13, 26, 0x06261C);
        }
        const char *zt = wartet ? T("wartet", "waiting") : laeuft ? lz_status(az_n(e, "s", -1)) : zu == 1 ? (sim ? T("geprüft", "checked") : T("gelöscht", "deleted"))
                       : zu == 2 ? T("Fehler", "error") : T("unverändert", "unchanged");
        uint32_t zf = wartet ? S_GRAU : laeuft ? S_TUERKIS : zu == 1 ? S_GRUEN : zu == 2 ? N_ROT : S_GRAU;
        text_rechts(xx + w - 20, cy + 9, 1, 24, zf, zt);
        int tx = sx + 19 + 20, tb = xx + w - 20 - textbreite(1, 24, zt) - 20 - tx;
        const char *nm = wartet ? (rest == 1 ? T("Noch 1 Eintrag", "1 more entry") : a_fmt(fa, T("Noch %d Einträge", "%d more entries"), rest)) : az_s(e, "n");
        const char *u = wartet ? T("kommt danach", "comes next") : az_s(e, "g");
        if (laeuft) u = lz_unter(u, az_n(e, "d", 0));   /* NEU 1.6 */
        if (!wartet) { u = lz_zeile2(az_s(e, "t"), u); nm = lz_name_kurz(nm, &u, tb); }   /* F-063, F-074: wie die ELF */
        if (laeuft) {   /* NEU 1.6: läuft durch statt abgeschnitten - die Kennung bleibt, solange es derselbe Eintrag ist */
            static char az_lauf_name[200]; static uintptr_t az_lauf_id = 1;
            if (strcmp(az_lauf_name, nm)) { utf8_kopie(az_lauf_name, sizeof az_lauf_name, nm); az_lauf_id++; }
            laufschrift_still(tx, cy - (u[0] ? 4 : -10), 1, 28, S_TEXT_W, nm, tb, (const void *)az_lauf_id);
        }
        else if (wartet) text_passend(tx, cy - (u[0] ? 4 : -10), 1, 28, 20, S_TEXT2, nm, tb);
        else text_passend(tx, cy - (u[0] ? 4 : -10), 1, 28, 22, S_TEXT_W, nm, tb);   /* NEU 1.7: erst kleiner, dann kürzen */
        if (u[0]) text_passend(tx, cy + 28, 0, 24, 18, S_GRAU, u, tb);
        zy += zh + 8;
    }
    az_wusstest(tv, rx + 32, zy + 4, rw - 64);
    {
        const char *t = az_b(x, "anh") ? (nr > 0 ? T("Hält nach diesem Eintrag an – der laufende wird noch fertig gelöscht.", "Stopping after this entry – the current one is still being finished.")
                                              : T("Hält an, bevor etwas gelöscht wird.", "Stopping before anything is deleted."))
                      : sim ? T("Simulation: Es wird nichts gelöscht.", "Simulation: nothing is deleted.") : T("Bitte die PS5 jetzt nicht ausschalten.", "Please do not switch off the PS5 now.");
        int hy = unten - 32 - 62;
        gold11(rx + 32, hy, rw - 64, 62, 14, 1);
        symbol(SYM_WARNUNG, rx + 32 + 20, hy + 16, 30, S_GOLD);
        text_passend(rx + 32 + 20 + 30 + 16, hy + 40, 0, 24, 20, S_GOLD_T, t, rw - 64 - 20 - 30 - 16 - 20);
    }
    bool anhalten = az_b(x, "anhalten");
    {
        int xx = R11_X, cy = FUSS11_Y + 22;
        text(xx, gl11(FUSS11_Y, 44, 24), 0, 24, S_GRAU, T("Geschützte Daten werden nicht angefasst.", "Protected data is never touched.")); xx += textbreite(0, 24, T("Geschützte Daten werden nicht angefasst.", "Protected data is never touched.")) + 32;
        if (anhalten) { knopf11(KN_O, xx, cy, S_TEXT2);
            { float an = halte_anteil11(true); if (an > 0.f) ring_teil(xx + 21, cy, 19.5f, 4.f, an, S_TUERKIS); }   /* NEU 1.4: Ring statt Balken */
            xx += 42 + 12; text(xx, gl11(FUSS11_Y, 44, 24), 0, 24, S_TEXT2, T("halten: nach diesem Eintrag anhalten", "hold: stop after this entry")); }
    }
    fuss11(NULL, 0, NULL);
}
static void az_schirm_leise(void);
static void az_schirm_ende(void);   /* NEU 1.4 (26.11.2026): Beenden ohne Ring */
static void az_schirm_fertig(const cJSON *tv)   /* wie schirm_fertig */
{
    const cJSON *x = az_o(tv, "fertig"), *es = az_o(x, "e");
    /* NEU 1.4 (da_Chris86 25.11.2026: "Was soll dieser Bildschirm für den User?"): nach geglücktem Deinstallieren keine Ergebnisseite -
     * der Hintergrund beendet sich gleich von selbst, die App schließt sich mit (Hauptschleife) */
    if (az_b(x, "deinst") && !az_b(x, "fehler")) { az_deinst_ende = true; az_schirm_ende(); return; }
    hintergrund11();
    bool sim = az_b(x, "sim"), fehler = az_b(x, "fehler");
    seite11_titel = fehler ? T("Ergebnis", "Result") : "";
    kopf_neu11(4, NULL);
    int en = az_n(x, "en", 0), nf = az_n(x, "nf", 0), ne = cJSON_GetArraySize(es);
    {
        int cx = R11_X + 75, cy = R11_O + 50 + 20 + 75;
        uint32_t f = fehler ? S_GOLD : S_GRUEN;
        leuchten(cx - 75, cy - 75, 150, 150, 75, 40, f, .45f); kreis(cx, cy, 75, f);
        if (fehler) text_mitte(cx, cy + 30, 3, 84, 0x241A05, "!"); else symbol(SYM_HAKEN, cx - 42, cy - 42, 84, 0x0D1119);
        const char *gt = az_s(x, "gt");
        const char *ti = fehler ? (nf == 1 ? T("Eins ist noch nicht weg.", "One thing is not gone yet.") : nf > 1 ? a_fmt(fa, T("%d sind noch nicht weg.", "%d are not gone yet."), nf) : T("Nicht alles hat geklappt.", "Not everything worked."))
                            : sim ? T("Simulation fertig.", "Simulation done.") : T("Alles gelöscht.", "All deleted.");
        int tx = R11_X + 150 + 40;
        const char *s1 = fehler ? T("Alles andere ist gelöscht · ", "Everything else is deleted · ") : "";
        const char *s3 = fehler ? T(" freigeräumt", " freed") : sim ? T(" würden frei · es wurde nichts gelöscht", " would be freed · nothing was deleted") : T(" freigeräumt · nichts ist übrig geblieben", " freed · nothing is left over");
        if (fehler && nf > 0 && nf >= en) { s1 = T("Es wurde nichts gelöscht.", "Nothing was deleted."); gt = ""; s3 = ""; }   /* NEU 1.4: angehalten, bevor etwas gelöscht war */
        if (az_b(x, "deinst")) { ti = deinst_titel(fehler, sim); s1 = ""; gt = ""; s3 = deinst_satz(fehler, sim); }   /* NEU 1.4 */
        text_passend(tx, cy + 4, 3, 72, 44, S_TEXT_W, ti, BREITE - R11_X - tx);
        int xx = tx; text(xx, cy + 56, 0, 30, S_TEXT2, s1); xx += textbreite(0, 30, s1);
        text(xx, cy + 56, 1, 30, fehler ? S_TEXT_W : S_GRUEN, gt); xx += textbreite(1, 30, gt);
        text_passend(xx, cy + 56, 0, 30, 22, S_TEXT2, s3, BREITE - R11_X - xx);
    }
    int y0 = R11_O + 50 + 20 + 150 + 30, unten = FUSS11_Y - 20, kw = fehler ? 560 : 520, lx = R11_X, rx = BREITE - R11_X - kw, lw = rx - 24 - lx;
    karte11_ruhig(lx, y0, lw, unten - y0, 20);   /* NEU 1.4: ruhiger Hintergrund für den Text */
    text_gesperrt(lx + 32, y0 + 24 + 24, 1, 24, S_GRAU2, T("ERGEBNIS", "RESULT"), .14f);
    b_hinweis hw[6]; int nh = 0; const cJSON *h;
    cJSON_ArrayForEach(h, az_o(x, "hw")) { if (nh >= 6) break; hw[nh++] = (b_hinweis){ az_s(h, "t"), az_farbe_c(az_s(h, "c")), az_sym(az_s(h, "s")) }; }
    int hinh = hinweise_zeichnen(0, 0, lw - 64 - 12, hw, nh, false); if (hinh > 190) hinh = 190;
    int ly = y0 + 24 + 24 + 22, lu = unten - 24 - hinh - 18, zh = 84;
    hinweise_box(lx + 32 + 4, unten - 24 - hinh, lw - 64 - 12, hinh, hw, nh);
    /* NEU 1.8 (da_Chris86 13.12.2026: "abgeschnitten und zu lau erklärt"): der Grund ganz lesbar - bis 4 Zeilen, alle Zeilen der Liste gleich hoch */
    int gz = 2; for (int i = 0; i < en && i < 16; i++) { const cJSON *e = cJSON_GetArrayItem(es, i); int n = erg_grund_zeilen(lx, lw, az_n(e, "z", 1), az_s(e, "gr")); if (n > gz) gz = n; }
    zh = 84 + (gz - 2) * 22;
    int platz = (lu - ly + 8) / (zh + 8), zeig = en < platz ? en : (platz > 1 ? platz - 1 : 0);
    if (zeig > ne) zeig = ne;
    if (en == 0 && az_b(x, "deinst") && !fehler) deinst_zeilen11(lx + 32, ly, lw - 64, lu - ly);   /* NEU 1.4 */
    else if (en == 0) text(lx + 32, ly + 40, 0, 26, S_GRAU, az_b(x, "deinst") ? deinst_leer() : sim ? T("In der Simulation wurde nichts gelöscht.", "Nothing was deleted in the simulation.") : T("Es wurde nichts gelöscht.", "Nothing was deleted."));
    for (int i = 0; i < zeig; i++) {
        const cJSON *e = cJSON_GetArrayItem(es, i); int yy = ly + i * (zh + 8), cy = yy + zh / 2, zu = az_n(e, "z", 1);
        bool fz = zu >= 2;
        if (fz) { flaeche f = { false, V1(0x1A1608, .9f), S_GOLD, 1, 1, 2, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, zh, 14, &f); }
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, zh, 14, &f); }
        const char *n1 = az_s(e, "n"), *n2 = az_s(e, "t");
        if (!erg_aufn_symbol(az_s(e, "i"), az_b(e, "v"), lx + 32 + 16, cy - 24, 48)) bild_kachel11(lx + 32 + 16, cy - 24, 48, 11, az_bild_e(az_s(e, "i")), az_n(e, "k", 0), n1, 1.f);   /* NEU 1.4: das Bild wie in der ELF (vorher nur Buchstaben) */
        const char *st = zu == 2 ? T("nicht gelöscht", "not deleted") : zu == 3 ? T("unverändert", "unchanged") : zu == 4 ? T("geschützt", "protected")
                       : sim ? T("geprüft", "checked") : T("gelöscht", "deleted");
        uint32_t sf = zu == 2 || zu == 4 ? S_GOLD : zu == 3 ? S_GRAU : S_GRUEN;
        int sw = textbreite(1, 26, st) + (zu <= 1 ? 36 : 0), sx = lx + lw - 32 - 20 - sw;
        if (zu <= 1) symbol(SYM_HAKEN, sx, cy - 14, 28, sf);
        text(sx + (zu <= 1 ? 36 : 0), cy + 9, 1, 26, sf, st);
        int tx = lx + 32 + 16 + 48 + 16, tb = sx - 20 - tx;
        const char *g = az_s(e, "g"), *unter = VERB(fa, n2, n2[0] && g[0] ? " · " : "", g);
        if (zu >= 2 && az_s(e, "gr")[0]) erg_grund_zeile(tx, cy, tb, n2[0] ? VERB(fa, n1, " · ", n2) : n1, az_s(e, "gr"), gz);   /* NEU 1.8 (Befund I6); PS5-Test 13.12.2026: mit dem Teil */
        else {
            n1 = lz_name_kurz(n1, &unter, tb);   /* F-074 */
            text_passend(tx, cy - (unter[0] ? 4 : -10), 1, 28, 22, S_TEXT_W, kuerzen_still(1, 22, n1, tb), tb);
            if (unter[0]) text_passend(tx, cy + 28, 0, 24, 18, S_GRAU, unter, tb);
        }
    }
    if (zeig < en) { int gez = 0; for (int i = 0; i < zeig; i++) if (az_n(cJSON_GetArrayItem(es, i), "z", 1) >= 2) gez++;
                     int rf = nf - gez > 0 ? nf - gez : 0;   /* nicht gelöschte unter den übrigen (nf = alle, vom Hintergrund) */
                     text(lx + 32 + 16, ly + zeig * (zh + 8) + 30, 0, 24, rf ? S_GOLD_T : S_GRAU, erg_rest_text(en - zeig, rf)); }
    if (!fehler) {
        int hh = 220; bool dn = az_b(x, "deinst");
        if (dn) deinst_info11(rx, y0, kw, hh);   /* NEU 1.4 */
        else { karte11(rx, y0, kw, hh, 20); int cx0 = rx + 24 + 32; ring(cx0, y0 + hh / 2, 31, 2, S_GRAU3); symbol(SYM_DOKUMENT, cx0 - 18, y0 + hh / 2 - 18, 36, S_SYM); }
        int cx = rx + 24 + 32, tx = cx + 32 + 24, tb = rx + kw - 24 - tx;
        /* 1.5 (PS5-Test 03.12.2026, Portugiesisch): Überschrift und Text eingepasst wie in app.c (lief über den Rand / 5. Zeile fehlte) */
        if (!dn) text_passend(tx, y0 + 52, 3, 28, 20, S_TEXT_W, T("Danach kurz Rückmeldung", "Then quick feedback"), tb);
        passend z = einpassen(0, 24, 24, 18, dn ? ""
                                   : T("Nach „Neu starten“ oder „Beenden“ fragt PS5 Cleanup kurz nach – Senden mit einem Knopfdruck, freiwillig. Kein Handy nötig.",
                                      "After Restart or Quit, PS5 Cleanup asks briefly – send with one press, optional. No phone needed."), tb, 4);
        for (int i = 0; i < z.z.n && i < 4; i++) text(tx, y0 + 94 + i * (z.gr + 10), 0, z.gr, S_TEXT2, z.z.z[i]);
        int bh = 130, by2 = unten - bh, by1 = by2 - 24 - bh;
        halte_karte_entwurf(rx, by1, kw, bh, -1.f, false, T("PS5 neu starten", "Restart PS5"), sim ? T("Simulation: wird nur angezeigt", "Simulation: only shown") : T("empfohlen – lädt alles frisch", "recommended – loads everything fresh"));
        { flaeche f = F_NEBEN11(); f.d = 2; f.rand = 0x3B4A63; f.rand_oben = f.rand_unten = 1; flaeche_zeichnen(rx, by2, kw, bh, 24, &f); }
        ring(rx + 24 + 26, by2 + bh / 2, 25, 2, S_GRAU); ring(rx + 24 + 26, by2 + bh / 2, 9, 2, S_TEXT2);
        text_passend(rx + 24 + 52 + 24, gl11(by2, bh, 30), 3, 30, 22, S_TEXT_W, az_b(x, "pflicht") ? T("Beenden (startet trotzdem neu)", "Quit (restarts anyway)") : T("Beenden", "Quit"), kw - (24 + 52 + 24) - 24);
        fussknopf kn[2] = { { KN_X, T("Neu starten", "Restart"), false }, { KN_O, T("Beenden", "Quit"), false } };
        fuss11(kn, 2, NULL);
    } else {
        int hh = 230; karte11(rx, y0, kw, hh, 20);
        text_gesperrt(rx + 32, y0 + 32 + 22, 1, 24, S_GRAU2, T("WENN ES WIEDER NICHT KLAPPT", "IF IT FAILS AGAIN"), .14f);
        zeilen z = umbrechen(0, 26, az_s(x, "wieder"), kw - 64);
        for (int i = 0; i < z.n && i < 4; i++) text(rx + 32, y0 + 32 + 22 + 48 + i * 38, 0, 26, S_TEXT, z.z[i]);
        int y2 = y0 + hh + 24, h2 = 230; karte11(rx, y2, kw, h2, 20);
        int cx = rx + 24 + 32; ring(cx, y2 + h2 / 2, 31, 2, S_GRAU3); symbol(SYM_DOKUMENT, cx - 18, y2 + h2 / 2 - 18, 36, S_SYM);
        int tx = cx + 32 + 24, tb = rx + kw - 24 - tx;
        text_passend(tx, y2 + 52, 3, 28, 20, S_TEXT_W, T("Fehler melden", "Report a problem"), tb);   /* 1.5: eingepasst */
        passend z2 = einpassen(0, 24, 24, 18, T("Mit Internet direkt senden, ohne Internet per QR-Code – wie bei der Rückmeldung. Das Protokoll kommt mit, keine persönlichen Daten.",
                                       "With internet, send directly; without internet, via QR code – like the feedback. The log is included, no personal data."), tb, 4);
        for (int i = 0; i < z2.z.n && i < 4; i++) text(tx, y2 + 94 + i * (z2.gr + 10), 0, z2.gr, S_TEXT2, z2.z.z[i]);
        int bh = 130;
        halte_karte_entwurf(rx, unten - bh, kw, bh, -1.f, false, T("Noch einmal versuchen", "Try again"), T("nur das, was übrig ist", "only what is left"));
        fussknopf kn[3] = { { KN_X, T("Noch einmal versuchen", "Try again"), false }, { KN_DREIECK, T("Fehler melden", "Report a problem"), false }, { KN_O, T("Beenden", "Quit"), false } };
        fuss11(kn, 3, NULL);
    }
}
/* ------------------------------------------------------------------ Alles bereinigen (schirm_komplett11 aus den Daten) */
static void az_schirm_komplett(const cJSON *tv)
{
    const cJSON *x = az_o(tv, "kb");
    hintergrund11();
    seite11_titel = T("Alles bereinigen", "Clean up everything");
    kopf_neu11(3, NULL);
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = (BREITE - 2 * R11_X - 24) / 2, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    karte11(lx, y0, lw, unten - y0, 20);
    text_passend(lx + 32, y0 + 32 + 40, 3, 44, 30, S_TEXT_W, T("Wo soll bereinigt werden?", "Where should it clean up?"), lw - 64);
    {
        zeilen z = umbrechen(0, 26, T("Alles Löschbare auf den gewählten Laufwerken – auch Spiele, Spielstände, Trophäen, Bilder und Videos.",
                                      "Everything deletable on the chosen drives – including games, saves, trophies, pictures and videos."), lw - 64);
        for (int i = 0; i < z.n && i < 3; i++) text(lx + 32, y0 + 32 + 40 + 44 + i * 38, 0, 26, S_TEXT2, z.z[i]);
    }
    int n = 0, ry = y0 + 32 + 40 + 44 + 2 * 38 + 24, rh = 110, fo = az_n(x, "f", 0);
    const cJSON *o;
    cJSON_ArrayForEach(o, az_o(x, "orte")) {
        bool fest = az_b(o, "fest"), an = az_b(o, "an"), fok = fo == n;
        if (fok && !fest) fokus11(lx + 32, ry, lw - 64, rh, 16, 2);
        else { flaeche f = F_FELD11(); flaeche_zeichnen(lx + 32, ry, lw - 64, rh, 16, &f); }
        text(lx + 32 + 24, ry + 46, 1, 30, S_TEXT_W, az_s(o, "n"));
        text_passend(lx + 32 + 24, ry + 84, 0, 26, 20, S_GRAU, az_s(o, "u"), lw - 64 - 48 - 100);
        if (fest) symbol(SYM_SCHLOSS, lx + lw - 32 - 24 - 28, ry + rh / 2 - 14, 28, S_GRAU);
        else schalter11(lx + lw - 32 - 24 - 72, ry + rh / 2, an, fok);
        ry += rh + 16; n++;
    }
    {
        const char *wt = az_s(x, "warn");
        passend p = einpassen(0, 26, 26, 20, wt, lw - 64 - 32 - 60, 3); p.lh = p.gr + 10;
        int wh = 32 + p.z.n * p.lh, wy = unten - 32 - wh;
        gold11(lx + 32, wy, lw - 64, wh, 14, 1);
        symbol(SYM_WARNUNG, lx + 32 + 20, wy + wh / 2 - 15, 30, S_GOLD);
        for (int i = 0; i < p.z.n; i++) text(lx + 32 + 20 + 30 + 16, wy + 16 + p.gr - 2 + i * p.lh, 0, p.gr, S_GOLD_T, p.z.z[i]);
    }
    int y = y0;
    {
        int h = 200; karte11(rx, y, rw, h, 20);
        text_gesperrt(rx + 32, y + 32 + 22, 1, 24, S_GRAU2, T("DAS WIRD FREI", "THIS WILL BE FREED"), .14f);
        text_passend(rx + 32, y + 32 + 22 + 80, 3, 72, 48, S_TEXT_W, az_s(x, "frei"), rw - 64);
        text_passend(rx + 32, y + h - 28, 0, 26, 22, S_TEXT2, az_s(x, "wo"), rw - 64);
        y += h + 24;
    }
    {
        zeilen z = umbrechen(0, 26, az_s(x, "bleibt"), rw - 56); if (z.n > 3) z.n = 3;
        int h = 24 + 44 + 12 + z.n * 38 + 20;
        gruen11(rx, y, rw, h, 20);
        { int scx = rx + 28 + 22, scy = y + 24 + 22; kreis(scx, scy, 26, farbmisch(S_GRUEN, S_HG, .22f)); ring(scx, scy, 25, 2, S_GRUEN); symbol(SYM_SCHILD_HAKEN, scx - 16, scy - 16, 32, S_GRUEN); }   /* 1.4 (PS5-Test 25.11.2026: Schild zu blass) */
        text(rx + 28 + 44 + 16, gl11(y + 24, 44, 32), 3, 32, S_TEXT_W, T("Bleibt unangetastet", "Stays untouched"));
        for (int i = 0; i < z.n; i++) text(rx + 28, y + 24 + 44 + 12 + 27 + i * 38, 0, 26, S_TEXT_W, z.z[i]);
        y += h + 24;
    }
    {
        int mh = unten - 112 - 24 - y, sh = az_speicher_danach(rx, y, rw, az_o(x, "sd"), false, mh);
        if (sh) az_speicher_danach(rx, y, rw, az_o(x, "sd"), true, mh);
    }
    bool passt = az_b(x, "passt");
    {
        const char *ein = az_s(x, "eingabe"); bool getippt = ein[0] != 0;
        int kh = 112, ky = unten - kh;
        const char *t1 = passt ? T("Bereit: △ drücken zum Bereinigen", "Ready: press △ to clean up") : getippt ? VERB(fa, T("Das ist nicht ", "That is not "), T("LÖSCHEN", "DELETE")) : T("LÖSCHEN eintippen", "Type DELETE");
        const char *t2 = passt ? T("eingetippt: ", "typed: ") : T("△ öffnet die Tastatur – erst dann wird bereinigt", "△ opens the keyboard – only then does it clean up");
        if (passt) t2 = VERB(fa, t2, ein);
        if (tastatur_offen) t2 = T("Tastatur ist offen …", "Keyboard is open …");   /* die Tastatur öffnet die TV-App selbst */
        halte_karte_entwurf(rx, ky, rw, kh, passt ? 1.f : 0.f, true, t1, t2);
    }
    fussknopf kn[3] = { { KN_X, T("Laufwerk an/aus", "Drive on/off"), false }, { KN_DREIECK, passt ? T("Bereinigen", "Clean up") : T("LÖSCHEN eintippen", "Type DELETE"), false },
                        { KN_O, T("Zurück", "Back"), false } };
    hinweis_ueber = unten - 112 - 16;
    fuss11(kn, 3, NULL);
}

/* ------------------------------------------------------------------ Rückmeldung (schirm_rueckmeldung aus den Daten) */
static int az_qr_n(const char *q) { const char *s = strchr(q, '/'); return q[0] ? (int)(s ? s - q : (long)strlen(q)) : 0; }
static void az_qr_malen(int x, int y, const char *q, int m)   /* wie qr_malen - die Module schickt der Hintergrund ("0"/"1", Zeilen mit "/") */
{
    int n = az_qr_n(q);
    rechteck(x, y, (n + 8) * m, (n + 8) * m, 0xFFFFFF);
    for (int j = 0; j < n; j++) {
        const char *z = q + (size_t)j * (size_t)(n + 1);
        if ((size_t)(z - q) + (size_t)n > strlen(q)) break;
        for (int i = 0; i < n; ) {
            if (z[i] != '1') { i++; continue; }
            int b = i; while (i < n && z[i] == '1') i++;
            rechteck(x + (4 + b) * m, y + (4 + j) * m, (i - b) * m, m, 0x000000);
        }
    }
}
static void az_schirm_rm(const cJSON *tv)
{
    const cJSON *x = az_o(tv, "rm");
    hintergrund11();
    int aktion = az_n(x, "aktion", 0), fo = az_n(x, "f", 0), wert = az_n(x, "w", 0), netz = az_n(x, "netz", 0), sd = az_n(x, "sd", 0);
    bool offline = az_b(x, "offline");
    {
        int cy = R11_O + 25, xx = R11_X;
        xx += logo11(xx, cy - 22) + 24; rechteck(xx, cy - 17, 2, 34, 0x222C3A); xx += 26;
        const char *ti = T("Kurz bevor du gehst", "Before you go");
        text(xx, gl11(cy - 22, 44, 30), 1, 30, S_TEXT, ti); xx += textbreite(1, 30, ti) + 24;
        if (az_s(x, "chip")[0]) {   /* NEU 2.0: Chip auch nach Sichern / Zurückholen (aktion 0) */
            const char *c = az_s(x, "chip");
            int cw = textbreite(1, 24, c) + 32;
            flaeche f = { false, V1(S_TUERKIS, .08f), S_TUERKIS, .7f, .7f, 1, 0, 0 }; flaeche_zeichnen(xx, cy - 23, cw, 46, 23, &f);
            text(xx + 16, gl11(cy - 23, 46, 24), 1, 24, S_TUERKIS, c);
        }
        const char *nt = az_s(x, "nt");
        int nw = textbreite(2, 24, nt) + 32 + 22, nx = BREITE - R11_X - nw;
        uint32_t nf = netz == 1 && !offline ? S_GRUEN : S_GRAU;
        flaeche f = { false, V1(netz == 1 && !offline ? S_GRUEN : 0xFFFFFF, .06f), netz == 1 && !offline ? S_GRUEN_R : 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(nx, cy - 23, nw, 46, 23, &f);
        kreis(nx + 22, cy, 6, nf); text(nx + 38, gl11(cy - 23, 46, 24), 2, 24, netz == 1 && !offline ? S_GRUEN : S_TEXT2, nt);
    }
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y + 44, lw = 1094, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    karte11(lx, y0, lw, unten - y0, 20);
    const char *aktt = az_s(x, "aktt");
    if (!offline) {
        text_passend(lx + 40, y0 + 40 + 50, 3, 56, 36, S_TEXT_W, az_s(x, "titel"), lw - 80);
        zeilen z = umbrechen(0, 28, az_s(x, "satz"), lw - 80); if (z.n > 3) z.n = 3;
        for (int i = 0; i < z.n; i++) text(lx + 40, y0 + 40 + 50 + 40 + 30 + i * 42, 0, 28, S_TEXT2, z.z[i]);
        int cy = y0 + 264, cw = (lw - 80 - 18) / 2, chh = 200;
        wahl_karte(lx + 40, cy, cw, chh, wert == 0, fo == 0, false, az_s(x, "ja"), az_s(x, "ja2"));
        wahl_karte(lx + 40 + cw + 18, cy, cw, chh, wert == 1, fo == 1, true, az_s(x, "nein"), T("Das Protokoll wird mitgeschickt", "The log is sent along"));
        int ty = cy + chh + 24, th = 98;
        if (wert == 1) {   /* NEU 1.4 (wie 1.3): bei "Nein" ein Tipp, was nicht geklappt hat (freiwillig) */
            int gh = 64, gw = (lw - 80 - 3 * 12) / 4, gr = az_n(x, "gr", 0), gfo = az_n(x, "gf", 0);
            const cJSON *gn = az_o(x, "gn");
            for (int i = 0; i < 4; i++) {
                int gx = lx + 40 + i * (gw + 12); bool an = gr == i + 1, fk = fo == 5 && gfo == i;
                const cJSON *gi = cJSON_GetArrayItem(gn, i); const char *nm = gi && cJSON_IsString(gi) ? gi->valuestring : "";
                if (fk) fokus11(gx, ty, gw, gh, 32, 2);
                else if (an) { flaeche f = F_FOKUS11(1); flaeche_zeichnen(gx, ty, gw, gh, 32, &f); }
                else { flaeche f = F_FELD11(); flaeche_zeichnen(gx, ty, gw, gh, 32, &f); }
                int gs = 24; while (gs > 18 && textbreite(2, gs, nm) > gw - 24) gs--;
                text_mitte(gx + gw / 2, ty + gh / 2 + 9, 2, gs, an || fk ? S_TEXT_W : S_TEXT2, kuerzen_still(2, gs, nm, gw - 24));
            }
            ty += gh + 16;
        }
        if (fo == 2) fokus11(lx + 40, ty, lw - 80, th, 16, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .035f), 0xFFFFFF, .18f, .18f, 1, 0, 0 }; flaeche_zeichnen(lx + 40, ty, lw - 80, th, 16, &f); }
        symbol(SYM_DOKUMENT, lx + 40 + 24, ty + th / 2 - 15, 30, S_TEXT2);
        const char *rt = az_s(x, "text");
        if (rt[0]) { text_passend(lx + 40 + 74, ty + 42, 1, 28, 22, S_TEXT_W, rt, lw - 80 - 98); text(lx + 40 + 74, ty + 76, 0, 24, S_GRAU, T("✕ ändert den Text", "✕ changes the text")); }
        else { text(lx + 40 + 74, ty + 42, 1, 28, S_TEXT_W, T("Kurz etwas dazuschreiben", "Add a short note")); text(lx + 40 + 74, ty + 76, 0, 24, S_GRAU, tastatur_offen ? T("Tastatur ist offen …", "Keyboard is open …") : T("freiwillig · bis 200 Zeichen · ✕ öffnet die Tastatur der PS5", "optional · up to 200 characters · ✕ opens the PS5 keyboard")); }
        int by = unten - 40 - 76;
        symbol(SYM_INFO, lx + 40, by - 70, 28, S_GRAU2);
        { zeilen hz = umbrechen(0, 26, az_s(x, "hw"), lw - 80 - 46); for (int i = 0; i < hz.n && i < 2; i++) text(lx + 40 + 46, by - 70 + 22 + i * 32, 0, 26, S_TEXT2, hz.z[i]); }
        int b1 = (lw - 80 - 18) * 47 / 100, b2 = lw - 80 - 18 - b1;
        knopf_breit(lx + 40, by, b1, 76, fo == 3, fo == 3, KN_X,   /* 1.4: blau nur, wenn ✕ ihn auslöst */ VERB(fa, T("Senden und ", "Send and "), aktt));
        knopf_breit(lx + 40 + b1 + 18, by, b2, 76, fo == 4, fo == 4, KN_O, VERB(fa, T("Ohne Rückmeldung ", "Without feedback: "), aktt));
    } else {
        text_passend(lx + 40, y0 + 40 + 50, 3, 56, 36, S_TEXT_W, az_s(x, "titel"), lw - 80);
        zeilen z = umbrechen(0, 28, az_s(x, "satz"), lw - 80); for (int i = 0; i < z.n && i < 3; i++) text(lx + 40, y0 + 40 + 50 + 40 + 30 + i * 42, 0, 28, S_TEXT2, z.z[i]);
        const char *q = az_s(x, "qr"); int qn = az_qr_n(q), qy = y0 + 300, qs = 340;
        if (qn > 0) { int m = qs / (qn + 8); if (m < 3) m = 3; int s = m * (qn + 8); rund(lx + 120, qy + (qs - s) / 2 - 10, s + 20, s + 20, 18, 0xFFFFFF); az_qr_malen(lx + 130, qy + (qs - s) / 2, q, m); }
        int sx = lx + 120 + qs + 60, sw = lx + lw - 40 - sx, yy = qy + 10;
        text(sx, yy + 30, 3, 32, S_TEXT_W, T("So geht es", "How it works")); yy += 64;
        const char *st[3] = { T("1. Code mit dem Handy scannen", "1. Scan the code with your phone"), T("2. „Hat geklappt“ oder „Hat nicht geklappt“ tippen", "2. Tap \"Worked\" or \"Did not work\""), T("3. Senden – erst dann geht etwas raus", "3. Send – only then is anything sent") };
        for (int i = 0; i < 3; i++) { zeilen qq = umbrechen(0, 28, st[i], sw); for (int j = 0; j < qq.n && j < 2; j++) text(sx, yy + 30 + j * 38, 0, 28, S_TEXT, qq.z[j]); yy += qq.n * 38 + 16; }
        { zeilen qq = umbrechen(0, 24, az_s(x, "qr_hw"), sw); for (int j = 0; j < qq.n && j < 4; j++) text(sx, yy + 26 + j * 30, 0, 24, S_GRAU, qq.z[j]); }
        int by = unten - 40 - 76;
        knopf_breit(lx + 40, by, lw - 80, 76, true, true, KN_X, az_s(x, "knopf"));
    }
    {
        const cJSON *kv = az_o(x, "kv"); int n = cJSON_GetArraySize(kv);
        int h = 28 + 34 + n * 56 + 12;
        karte11(rx, y0, rw, h, 20);
        text_gesperrt(rx + 32, y0 + 28 + 24, 1, 24, S_GRAU2, offline ? T("DAS STECKT IM QR-CODE", "WHAT THE QR CODE HOLDS") : T("DAS WIRD GESENDET", "THIS WILL BE SENT"), .14f);
        for (int i = 0; i < n; i++) {
            const cJSON *p = cJSON_GetArrayItem(kv, i); int yy = y0 + 28 + 34 + i * 56;
            text(rx + 32, yy + 38, 0, 26, S_GRAU, az_s(p, "k"));
            text_passend(rx + 32 + 246, yy + 38, 2, 26, 20, S_TEXT_W, az_s(p, "v"), rw - 64 - 246);
            rechteck(rx + 32, yy + 55, rw - 64, 1, 0x1E2A3A);
        }
        int gy = y0 + h + 24, gh = 140;
        gruen11(rx, gy, rw, gh, 20);
        symbol(SYM_SCHILD_HAKEN, rx + 32, gy + gh / 2 - 15, 30, S_GRUEN);
        text(rx + 32 + 44, gy + 44, 3, 28, S_TEXT_W, T("Nie dabei", "Never included"));
        zeilen z = umbrechen(0, 24, T("Konten, Passwörter, IP- und MAC-Adressen, Seriennummer", "Accounts, passwords, IP and MAC addresses, serial number"), rw - 64 - 44);
        for (int i = 0; i < z.n && i < 2; i++) text(rx + 32 + 44, gy + 80 + i * 30, 0, 24, S_TEXT, z.z[i]);
    }
    if (sd == 1 || sd == 2 || sd == 3) {
        abdunkeln();
        int w = 900, h = 150, xx = (BREITE - w) / 2, y = (HOEHE - h) / 2;
        if (sd == 3) gold11(xx, y, w, h, 22, 2); else if (sd == 2) gruen11(xx, y, w, h, 22); else karte11(xx, y, w, h, 22);
        int cx = xx + 36 + 38, cy = y + h / 2;
        if (sd == 2) { kreis(cx, cy, 38, S_GRUEN); symbol(SYM_HAKEN, cx - 20, cy - 20, 40, 0x06261C); }
        else if (sd == 3) { ring(cx, cy, 36, 3, S_GOLD); text_mitte(cx, cy + 14, 3, 40, S_GOLD, "!"); }
        else { ring(cx, cy, 30, 5, 0x2A3644); ring_teil(cx, cy, 30, 5, (float)(SDL_GetTicks() % 1200) / 1200.f, S_TUERKIS); lauf_aktiv = true; }
        text(cx + 38 + 28, cy - 6, 3, 34, S_TEXT_W, az_s(x, "s1"));
        text_passend(cx + 38 + 28, cy + 32, 0, 26, 22, S_TEXT2, az_s(x, "s2"), xx + w - 36 - (cx + 38 + 28));
    }
}
/* ------------------------------------------------------------------ Protokoll-Ansicht und "Bedienung im Browser" (schirm_protokoll, schirm_fern_info) */
static int az_rm_kasten(const cJSON *k, int x, int y, int w, int max_h)   /* rueckmeldung_kasten - Code und Texte vom Hintergrund (tv.prot_rm) */
{
    const char *q = az_s(k, "qr"); int n = az_qr_n(q);
    if (n <= 0) return 0;
    const char *info = az_s(k, "info"), *schutz = az_s(k, "schutz"), *eintippen = az_s(k, "adr");
    zeilen zi = umbrechen(0, 18, info, w - 40), zs = umbrechen(0, 18, schutz, w - 40), za = umbrechen(0, 17, eintippen, w - 40);
    int kopf = 54, texth = (zi.n + zs.n + za.n) * 24 + 36, platz = max_h - kopf - texth - 16;
    if (platz > w - 60) platz = w - 60;
    int m = platz / (n + 8);
    if (m < 3) return 0;
    int s = m * (n + 8), h = kopf + s + texth + 16;
    karte(x, y, w, h, F_RAND, F_KARTE2);
    text(x + 20, y + 36, 1, 22, F_TEXT, T("Rückmeldung (freiwillig)", "Feedback (optional)"));
    az_qr_malen(x + (w - s) / 2, y + kopf, q, m);
    int ty = y + kopf + s + 34;
    for (int i = 0; i < zi.n; i++, ty += 24) text(x + 20, ty, 0, 18, F_TEXT, zi.z[i]);
    ty += 6;
    for (int i = 0; i < zs.n; i++, ty += 24) text(x + 20, ty, 0, 18, F_GRAU, zs.z[i]);
    ty += 6;
    for (int i = 0; i < za.n; i++, ty += 24) text(x + 20, ty, 0, 17, F_GRAU, za.z[i]);
    return h;
}
static void az_schirm_protokoll(const cJSON *tv)
{
    abdunkeln();
    karte(60, 40, BREITE - 120, HOEHE - 80, F_BLAU, F_KARTE);
    text(100, 100, 1, 30, F_TEXT, T("Protokoll", "Log"));
    text(330, 100, 0, 20, az_b(tv, "prot_gelb") ? F_GELB : F_GRAU, az_s(tv, "prot_wo"));
    sliste l = {0};
    pthread_mutex_lock(&az_m); for (int i = 0; i < az_prot_n; i++) sl_add(fa, &l, a_kopie(fa, az_prot[i])); pthread_mutex_unlock(&az_m);
    const int qr_w = 540;
    int lb = az_rm_kasten(az_o(tv, "prot_rm"), BREITE - 100 - qr_w, 140, qr_w, HOEHE - 140 - 110) > 0 ? BREITE - 220 - qr_w - 30 : BREITE - 220;
    zeilen z = umbrechen(0, 20, sl_join(fa, &l, "\n"), lb);
    int max = (HOEHE - 260) / 25, sc = az_n(tv, "psc", 0);
    if (sc > z.n - max) sc = z.n - max;
    if (sc < 0) sc = 0;
    for (int i = sc; i < z.n && i < sc + max; i++) text(100, 150 + (i - sc) * 25, 0, 20, F_TEXT, z.z[i]);
    if (az_b(tv, "prot_usb"))
        text(100, HOEHE - 70, 0, 20, F_GRAU, T("↑↓ blättern  ·  L1/R1 seitenweise  ·  □ auf USB-Laufwerk speichern  ·  ○ oder Options: schließen", "↑↓ scroll  ·  L1/R1 page  ·  □ save to USB drive  ·  ○ or Options: close"));
    else
        text(100, HOEHE - 70, 0, 20, F_GRAU, T("↑↓ blättern  ·  L1/R1 seitenweise  ·  ○ oder Options: schließen", "↑↓ scroll  ·  L1/R1 page  ·  ○ or Options: close"));
}
static void az_schirm_fern_info(const cJSON *fi)
{
    const char *a = az_s(fi, "a"), *st = az_s(fi, "st"); int sk = az_n(fi, "sk", 0);
    int w = 1280, h = 600, x, y; fern_karte(w, h, &x, &y);
    text(x + 44, y + 72, 1, 34, N_TEXT, T("Bedienung im Browser", "Control in a browser"));
    int n = qr_kodieren(a), m = n > 0 ? 360 / (n + 8) : 0, qs = n > 0 && m >= 3 ? m * (n + 8) : 0;
    if (qs) qr_malen(x + 44, y + 112, n, m);
    int tx = x + 44 + (qs ? qs + 44 : 0), tw = x + w - 44 - tx, yy = y + 146;
    text(tx, yy, 0, 26, N_GRAU, T("Im Browser am Handy oder PC öffnen:", "Open in a browser on your phone or PC:"));
    text_passend(tx, yy + 62, 1, 44, 28, N_FOKUS, a, tw);
    yy += 122;
    if (st[0]) yy += absatz(tx, yy, 0, 24, sk == 1 ? N_GRUEN : sk == 2 ? N_GELB : N_GRAU, st, tw, 34) + 18;
    yy += absatz(tx, yy, 0, 24, N_TEXT, T("Einfach öffnen – ohne Anmeldung. Bedienen mit Maus, Tastatur oder Finger. Am Handy geht es auch über den QR-Code.",
                                          "Just open it – no sign-in. Use mouse, keyboard or touch. On a phone you can also scan the QR code."), tw, 34) + 14;
    absatz(tx, yy, 0, 24, N_GRAU, T("Gelöscht wird nur nach denselben Fragen wie am Fernseher. Die Seite gibt es nur im Heimnetz und nur, solange PS5 Cleanup läuft.",
                                    "Deleting needs the same confirmations as on the TV. The page is only available in the home network and only while PS5 Cleanup is running."), tw, 34);
    int kx = x + 44, ky = y + h - 42;
    knopf_glyph(KN_O, kx, ky, N_GRAU2, 0xE6EAF0); kx += knopf_breite(KN_O) + 12; text(kx, ky + 9, 0, 24, N_GRAU, T("schließen", "close"));
}
/* ------------------------------------------------------------------ Sonys Tastatur öffnet die TV-App selbst (der Hintergrund hat keinen Bildschirm) */
static char az_tipp[640];   /* NEU 1.4: Platz für den Text der Rückmeldung - die Tastatur erlaubt 200 Zeichen, als UTF-8 höchstens 600 Byte (Codex-Prüfung 543 P2) - vorher 64 */ static bool az_tipp_gesehen; static Uint32 az_tipp_seit; static int az_tipp_nr = -1;
static void az_kurz(const char *t, Uint32 ms) { snprintf(hinweis_kurz, sizeof hinweis_kurz, "%s", t); hinweis_bis = az_kurz_bis = SDL_GetTicks() + ms; if (!hinweis_bis) hinweis_bis = az_kurz_bis = 1; neu_zeichnen(); }
static bool az_tipp_rm;   /* die Tastatur gehört zur Rückmeldung (Befehl "rm_text") */
static void az_tipp_senden(bool fertig)
{
    if (az_tipp_rm && !fertig) return;   /* der Text der Rückmeldung wird erst übernommen, wenn die Tastatur zu ist (wie rm_nachfuehren) */
    cJSON *j = cJSON_CreateObject(); fj_s(j, "b", az_tipp_rm ? "rm_text" : "tippen"); if (az_tipp_rm) fj_b(j, "tv", true); fj_roh(j, "t", az_tipp); fj_n(j, "nr", az_tipp_nr); if (fertig) fj_b(j, "fertig", true);
    char *s = cJSON_PrintUnformatted(j); cJSON_Delete(j);
    if (s) { az_befehl(s); free(s); }
}
static bool az_tastatur_noetig(int t)   /* öffnet diese Taste am Fernseher die Tastatur? (taste_komplett11 △, taste_dialog ✕ auf dem Feld) */
{
    const cJSON *tv = az_o(AZ, "tv"); const char *s = az_s(tv, "s");
    if (!AZ || az_b(tv, "prot") || az_b(tv, "opt")) return false;
    if (az_ist(s, "komplett")) return t == T_DREIECK && !az_b(az_o(tv, "kb"), "passt");
    if (az_ist(s, "best")) return t == T_X && az_b(az_o(tv, "best"), "tippen") && az_n(tv, "df", 0) == 0;
    if (az_ist(s, "rm")) { const cJSON *r = az_o(tv, "rm"); return t == T_X && !az_b(r, "offline") && !az_n(r, "sd", 0) && az_n(r, "f", 0) == 2; }   /* Text zur Rückmeldung */
    return false;
}
static void az_tipp_auf(void)
{
    if (tastatur_offen) return;
    az_tipp[0] = 0; az_tipp_nr = az_n(az_o(AZ, "frage"), "nr", -1);
    az_tipp_rm = az_ist(az_s(az_o(AZ, "tv"), "s"), "rm");
    tastatur_offen = true; az_tipp_gesehen = false; az_tipp_seit = SDL_GetTicks();
    SDL_StartTextInput();
    az_tipp_senden(false);   /* wie tastatur_auf: die alte Eingabe ist weg */
    neu_zeichnen();
}
static void az_tipp_pruefen(void)   /* aus der Hauptschleife - wie programm(): Tastatur zu = fertig getippt */
{
    if (!tastatur_offen) return;
    bool sichtbar = SDL_IsScreenKeyboardShown(fenster);
    if (sichtbar) az_tipp_gesehen = true;
    if ((az_tipp_gesehen && !sichtbar) || (!az_tipp_gesehen && SDL_GetTicks() - az_tipp_seit > 3000)) {
        tastatur_offen = false; SDL_StopTextInput();
        if (!az_tipp_gesehen && !az_tipp[0]) {
            az_kurz(T("Die Tastatur ließ sich nicht öffnen.", "The keyboard could not be opened."), 3000);
            /* NEU 1.4: warum - ins Protokoll (der Grund kommt aus ps5app_sdl.c) */
            cJSON *j = cJSON_CreateObject(); fj_s(j, "b", "zeit"); fj_s(j, "t", VERB(fa, "Tastatur nicht offen: ", SDL_GetError()[0] ? SDL_GetError() : "kein Grund"));
            char *js = cJSON_PrintUnformatted(j); cJSON_Delete(j); if (js) { az_befehl(js); free(js); }
        }
        else az_tipp_senden(true);
        neu_zeichnen();
    }
}
/* ------------------------------------------------------------------ Tafel "Optionen" und Update-Fenster (optionen11, upd_dialog11) */
static void az_upd(const cJSON *u)   /* wie upd_dialog11 - Stand, Fokus und Texte vom Hintergrund */
{
    abdunkeln();
    const char *un = az_s(u, "un");
    bool ab = az_b(u, "ab");
    int sh = upd_streifen_hoehe();   /* NEU 1.8: Streifen "NEU IN x" wie upd_dialog11 */
    int w = 1080, h = 654 + sh, x = (BREITE - w) / 2, y = (HOEHE - h) / 2, st = az_n(u, "st", 0), fo = az_n(u, "f", 0);
    gold11(x, y, w, h, 24, 2);
    { flaeche f = { true, V2(180, 0x1E2A38, .8f, 0x141D28, .85f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 2, y + 2, w - 4, h - 4, 22, &f); }
    int cx = x + 48 + 38, cy = y + 48 + 38;
    kreis(cx, cy, 38, 0x3A2A08); ring(cx, cy, 37, 2, S_GOLD); lade_symbol(cx - 18, cy - 18, 36, S_GOLD);
    text(cx + 38 + 22, cy - 2, 3, 44, S_TEXT_W, a_fmt(fa, T("Update auf Version %s", "Update to version %s"), un));
    text(cx + 38 + 22, cy + 40, 0, 28, S_TEXT2, st == 1 ? T("Wird geladen und geprüft …", "Downloading and checking …") : st == 2 ? T("Fertig.", "Done.") : st == 3 ? T("Hat nicht geklappt.", "Did not work.")
                                                     : ab ? VERB(fa, T("Soll die alte Version ", "Replace the old version "), az_s(u, "alt"), T(" ersetzt werden?", "?"))
                                                          : T("Die neue Version kommt neben die alte.", "The new version is placed next to the old one."));
    if (sh) upd_streifen11(x + 48, y + 160, w - 96, un);
    int bx = x + 48, by = y + 160 + sh, bw = w - 96, bh = 276;
    { flaeche f = { false, V1(0xFFFFFF, .05f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx, by, bw, bh, 16, &f); }
    if (st == 0) {
        const char *k[3] = { T("Ort: ", "Location: "), T("Ersetzen: ", "Replace: "), T("Zusätzlich: ", "Additionally: ") };
        const char *v[3] = { az_s(u, "ort"), T("Die neue Version wird geladen und geprüft, erst dann wird die alte gelöscht.", "The new version is downloaded and checked, only then is the old one deleted."),
                             T("Die neue Version kommt als eigene Datei daneben, beide bleiben.", "The new version is placed next to it as its own file, both stay.") };
        if (!ab) {
            k[1] = T("Alte Version: ", "Old version: "); v[1] = T("PS5 Cleanup hat seine bisherige Programmdatei nicht sicher gefunden – darum wird nichts gelöscht.", "PS5 Cleanup could not reliably find its current program file – so nothing is deleted.");
            k[2] = T("Danach: ", "Afterwards: "); v[2] = T("Die neue Version kommt als eigene Datei daneben. Die alte bitte selbst löschen.", "The new version is placed next to it as its own file. Please delete the old one yourself.");
        }
        int yy = by + 24;
        for (int i = 0; i < 3; i++) {
            int kw2 = textbreite(1, 26, k[i]); text(bx + 24, yy + 26, 1, 26, S_TEXT_W, k[i]);
            zeilen z = umbrechen(0, 26, v[i], bw - 48 - kw2); for (int q = 0; q < z.n && q < 2; q++) text(bx + 24 + (q ? 0 : kw2), yy + 26 + q * 38, 0, 26, S_TEXT, z.z[q]);
            yy += (z.n > 1 ? 2 : 1) * 38 + 10;
        }
    } else {
        const char *gr = az_s(u, "grund");
        const char *t = st == 1 ? T("Bitte warten – gleich fertig.", "Please wait – almost done.")
                      : st == 2 && az_s(u, "ft")[0] ? az_s(u, "ft")   /* NEU 1.8: fertiger Text vom Hintergrund (upd_fertig_text) */
                      : st == 2 ? VERB(fa, az_b(u, "da") ? T("Die neue Version lag schon da: ", "The new version was already there: ") : T("Abgelegt: ", "Saved: "), az_s(u, "ziel"),
                                       T(". Zum Starten künftig diese Datei nehmen: ", ". From now on, start this file: "), az_s(u, "datei"), ".", az_s(u, "ai"))
                                : VERB(fa, gr, satzende(gr) ? "" : ".", T(" Die alte Version bleibt unverändert.", " The old version stays unchanged."));
        zeilen z = umbrechen(0, 26, t, bw - 48); for (int q = 0; q < z.n && q < 5; q++) text(bx + 24, by + 24 + 26 + q * 38, 0, 26, st == 3 ? S_GOLD_T : S_TEXT, z.z[q]);
        if (st == 1) { ring(bx + bw - 60, by + bh / 2, 26, 5, 0x2A3644); ring_teil(bx + bw - 60, by + bh / 2, 26, 5, (float)(SDL_GetTicks() % 1200) / 1200.f, S_TUERKIS); lauf_aktiv = true; }
    }
    int ky = by + bh + 24, kh = 100, kw = (bw - 18) / 2;
    if (st == 0) {
        if (ab) {
            knopf_breit2(bx, ky, kw, kh, fo == 0, fo == 0, KN_X, T("Ja, ersetzen", "Yes, replace"), T("empfohlen", "recommended"));
            knopf_breit2(bx + kw + 18, ky, kw, kh, fo == 1, fo == 1, KN_X, T("Nein, zusätzlich ablegen", "No, keep both"),
                         a_fmt(fa, T("ps5cleanup_v%s.elf daneben", "ps5cleanup_v%s.elf next to it"), un));
        } else knopf_breit2(bx, ky, bw, kh, true, true, KN_X, T("Update holen", "Get update"), a_fmt(fa, T("ps5cleanup_v%s.elf kommt daneben", "ps5cleanup_v%s.elf goes next to it"), un));
        upd_hinweiszeile(bx, ky + kh + 40, bw, T("Geht beim Laden etwas schief, bleibt die alte Version unverändert.", "If the download fails, the old version stays unchanged."), T("zurück", "back"));
    } else if (st == 2) {
        if (az_b(u, "start")) knopf_breit2(bx, ky, kw, kh, fo == 0, fo == 0, KN_X, T("Neue Version starten", "Start the new version"), T("PS5 Cleanup startet sie selbst", "PS5 Cleanup starts it itself"));   /* NEU 1.6 */
        else knopf_breit2(bx, ky, kw, kh, fo == 0, fo == 0, KN_X, T("PS5 Cleanup beenden", "Quit PS5 Cleanup"), T("dann die neue Datei starten", "then start the new file"));
        knopf_breit2(bx + kw + 18, ky, kw, kh, fo == 1, fo == 1, KN_X, T("Weiter mit dieser Version", "Continue with this version"), VERB(fa, T("Version ", "Version "), az_s(u, "alt")));
        upd_hinweiszeile(bx, ky + kh + 40, bw, "", T("weiter mit dieser Version", "continue with this version"));
    } else if (st == 3) knopf_breit(bx, ky, bw, kh, true, true, KN_X, T("Schließen", "Close"));
}
/* NEU 1.8 (da_Chris86 13.12.2026 12:28, Optionen: "schnell hoch und runter ... irgendwann kommt PS5 Cleanup nicht mehr hinterher"): jedes Bild
 * wartete, bis der Hintergrund den Tastendruck verarbeitet und seinen Stand geschickt hatte. Jetzt bewegt die Anzeige die Markierung sofort
 * selbst (wie taste_optionen11: hoch/runter, am Rand stehen bleiben) und schickt den Tastendruck wie bisher. Hat der Hintergrund denselben
 * Stand erreicht und ist nichts mehr unterwegs - oder 1,5 s nach dem letzten Druck -, gilt wieder sein Stand. */
static void az_opt_bewegen(int t)
{
    const cJSON *tv = az_o(AZ, "tv");
    if (t == T_KREIS || t == T_OPTIONS || t == T_X) { az_opt_lokal = -1; return; }   /* Prüfung 672 P3-4: Schließen/Öffnen/Ausführen - ab da gilt der Hintergrund */
    if (!az_b(tv, "opt") || az_b(tv, "upd_offen") || (t != T_HOCH && t != T_RUNTER)) return;
    const cJSON *o = az_o(tv, "optionen"); int n = cJSON_GetArraySize(az_o(o, "z"));
    if (!o || n <= 0) return;
    int fo = az_opt_lokal >= 0 ? az_opt_lokal : az_n(o, "f", 0);
    if (t == T_HOCH && fo > 0) fo--; else if (t == T_RUNTER && fo < n - 1) fo++; else return;
    az_opt_lokal = fo; az_opt_zeit = SDL_GetTicks() ? SDL_GetTicks() : 1;
}
static void az_optionen(const cJSON *tv)   /* wie optionen11 */
{
    const cJSON *o = az_o(tv, "optionen"), *zs = az_o(o, "z");
    if (!o) return;
    abdunkeln();
    int n = cJSON_GetArraySize(zs), fo = az_n(o, "f", 0);
    if (az_opt_lokal >= 0) {   /* NEU 1.8: eigene Markierung, bis der Hintergrund nachgezogen hat */
        pthread_mutex_lock(&az_sende_m); bool unterwegs = az_sende_n > 0 || az_sende_laufend; pthread_mutex_unlock(&az_sende_m);
        if ((fo == az_opt_lokal && !unterwegs) || SDL_GetTicks() - az_opt_zeit > 1500 || az_opt_lokal >= n) az_opt_lokal = -1;
        else fo = az_opt_lokal;
    }
    int x = 1080, w = BREITE - R11_X - x, y = R11_O, h = HOEHE - 48 - y;
    karte11(x, y, w, h, 24);
    { flaeche r = { false, V1(0, 0), 0x2A4A7A, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 24, &r); }
    knopf11(KN_OPT, x + 34 + 20 - 21, y + 54, S_TEXT_W);   /* NEU 1.4 (da_Chris86 25.11.2026): dasselbe Zeichen wie die Taste in der Fußleiste */
    text(x + 34 + 40 + 20, y + 54 + 16, 3, 40, S_TEXT_W, T("Optionen", "Options"));
    opt_kostenlos(x + w - 34, y, x + 34 + 40 + 20 + textbreite(3, 40, T("Optionen", "Options")) + 24);   /* E-3012-07 */
    const char *un = az_s(o, "un");
    /* NEU 1.4 (da_Chris86 23.11.2026 16:36: "im Optionsmenü sind die Texte voll abgeschnitten"): ab 9 Einträgen (App: nach dem Nachschauen 9,
     * mit Deinstallieren 10) wurden die Zeilen einzeilig und der Zusatz rechts gekürzt. Jetzt: enger zusammen, Info-Karte flacher, jede Zeile
     * bleibt zweizeilig mit ganzem Text (kleinere Schrift). */
    bool eng = !un[0] && n >= 9;
    int fy = y + h - 34 - 22, ry = y + 100, rg = eng ? 6 : 10;
    bool voll = un[0] && n > 0 && (fy - 34 - 256 - 20 - ry - (n - 1) * rg) / n >= 80;
    int ih = eng ? 84 : !un[0] ? 110 : voll ? 256 : 170, iy = fy - 34 - ih;
    int rh = n > 0 ? (iy - 20 - ry - (n - 1) * rg) / n : 96; if (rh > 96) rh = 96;
    for (int i = 0; i < n; i++) {
        const cJSON *z = cJSON_GetArrayItem(zs, i);
        int yy = ry + i * (rh + rg);
        if (fo == i) fokus11(x + 32, yy, w - 64, rh, 14, 2); else { flaeche f = F_FELD11(); flaeche_zeichnen(x + 32, yy, w - 64, rh, 14, &f); }
        const char *t1 = az_s(z, "t1"), *t2 = az_s(z, "t2");
        bool zwei = rh >= 76, zwei_klein = !zwei && rh >= 52;
        if (zwei_klein) {   /* NEU 1.4: zweizeilig, kleinere Schrift - nichts abgeschnitten */
            text(x + 32 + 24, yy + rh / 2 - 6, 3, 24, S_TEXT_W, t1);
            text_passend(x + 32 + 24, yy + rh / 2 + 20, 0, 20, 17, S_TEXT2, t2, w - 64 - 48 - 40);
        } else {
        text(x + 32 + 24, zwei ? yy + rh / 2 - 4 : gl11(yy, rh, 28), 3, 28, S_TEXT_W, t1);
        if (zwei) text_passend(x + 32 + 24, yy + rh / 2 + 28, 0, 24, 20, S_TEXT2, t2, w - 64 - 48 - 40);
        else {   /* 1.4: rechts nur so breit, wie neben dem Titel Platz ist (PS5-Test 22.11.2026: "PS5 Cleanup deinstallieren" lief in den Zusatz) */
            int frei = w - 64 - 24 - textbreite(3, 28, t1) - 24 - 56; if (frei > w / 2 - 60) frei = w / 2 - 60;
            if (frei >= 60) text_rechts(x + w - 32 - 56, gl11(yy, rh, 24), 0, 24, S_TEXT2, kuerzen_still(0, 24, t2, frei));
        }
        }
        symbol(SYM_RECHTS, x + w - 32 - 24 - 22, yy + rh / 2 - 11, 22, S_TEXT2);
    }
    if (un[0]) gold11(x + 32, iy, w - 64, ih, 18, 2); else { flaeche f = F_FELD11(); flaeche_zeichnen(x + 32, iy, w - 64, ih, 18, &f); }
    symbol(SYM_INFO, x + 32 + 24, iy + (eng ? 24 : 36), 34, un[0] ? S_GOLD : S_TEXT2);
    text(x + 32 + 24 + 34 + 22, iy + (eng ? 38 : 52), 3, 28, S_TEXT_W, T("Info", "Info"));
    text(x + 32 + 24 + 34 + 22, iy + (eng ? 68 : 86), 0, 24, S_TEXT2, az_s(o, "info"));
    if (un[0]) {
        const char *bt = VERB(fa, T("Neues Update: ", "New update: "), un); int bw2 = textbreite(1, 24, bt) + 32, bx2 = x + w - 32 - 24 - bw2;
        rund(bx2, iy + 18, bw2, 40, 20, S_GOLD); text(bx2 + 16, gl11(iy + 18, 40, 24), 1, 24, 0x241A05, bt);
    }
    if (un[0] && !voll) {
        lade_symbol(x + 32 + 24 + 2, iy + 112, 28, S_GOLD);
        text_passend(x + 32 + 24 + 46, iy + 136, 0, 24, 20, S_TEXT2, VERB(fa, "△ ", T("Update holen", "Get update"), " – ", az_s(o, "ortn")), w - 64 - 48 - 46);
    }
    if (un[0] && voll) {
        int ux = x + 32 + 24, uy = iy + 120, uw = w - 64 - 48, uh = ih - 120 - 24;
        { flaeche f = { false, V1(0xFFFFFF, .05f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(ux, uy, uw, uh, 14, &f); }
        lade_symbol(ux + 20, uy + uh / 2 - 14, 28, S_GOLD);
        text(ux + 20 + 28 + 18, uy + 40, 3, 28, S_TEXT_W, T("Update holen", "Get update"));
        text_passend(ux + 20 + 28 + 18, uy + 76, 0, 24, 20, S_TEXT2, az_s(o, "ort"), uw - 20 - 28 - 18 - 80);
        int kx = ux + uw - 20 - 52; flaeche k = { false, V1(0, 0), S_GOLD, 1, 1, 2, 0, 0 }; flaeche_zeichnen(kx, uy + uh / 2 - 21, 52, 42, 10, &k);
        symbol(SYM_KN_DREIECK, kx + 14, uy + uh / 2 - 12, 24, S_GOLD);
    }
    int kx = x + 32, cy = fy;
    /* NEU 1.4 (da_Chris86 25.11.2026: "das ist alles so blass"): hell und kräftig wie die Fußleiste */
    knopf11(KN_X, kx, cy, S_TEXT_W); kx += 42 + 12; text(kx, gl11(cy - 22, 44, 24), 1, 24, S_TEXT_W, T("Öffnen", "Open")); kx += textbreite(1, 24, T("Öffnen", "Open")) + 32;
    knopf11(KN_O, kx, cy, S_TEXT_W); kx += 42 + 12; text(kx, gl11(cy - 22, 44, 24), 1, 24, S_TEXT_W, T("Schließen", "Close")); kx += textbreite(1, 24, T("Schließen", "Close")) + 32;
    if (un[0]) { knopf11(KN_DREIECK, kx, cy, S_TEXT_W); kx += 42 + 12; text(kx, gl11(cy - 22, 44, 24), 1, 24, S_TEXT_W, T("Update holen", "Get update")); }
    if (az_b(tv, "upd_offen")) az_upd(az_o(tv, "upd"));
}
/* ------------------------------------------------------------------ noch nicht übertragene Seiten (bis S4) und keine Verbindung */
static void az_schirm_platzhalter(const char *titel, const char *satz)
{
    SDL_Surface *sb = start_bild_holen();
    if (sb) {   /* NEU 1.4 (da_Chris86 24.11.2026): das Startbild als Hintergrund, die Meldung als schmale Karte darunter */
        SDL_Rect r = { 0, 0, BREITE, HOEHE }; SDL_BlitSurface(sb, NULL, ziel, &r);
        /* NEU 1.4 (da_Chris86 25.11.2026: "... nur eine EL…" war abgeschnitten): der Satz wird umbrochen, die Karte wächst mit */
        zeilen z = umbrechen(0, 24, satz, 1100 - 64); int zn = z.n > 4 ? 4 : z.n;
        int w = 1100, h = 150 + (zn > 1 ? (zn - 1) * 34 : 0), x = (BREITE - w) / 2, y = HOEHE - h - 60;
        karte11_ruhig(x, y, w, h, 24);
        text_mitte(BREITE / 2, y + 64, 3, 36, S_TEXT_W, titel);
        for (int i = 0; i < zn; i++) text_mitte(BREITE / 2, y + 112 + i * 34, 0, 24, S_TEXT2, z.z[i]);
        return;
    }
    hintergrund11();
    kopf11("PS5 Cleanup", 0);
    int w = 1100, h = 260, x = (BREITE - w) / 2, y = (HOEHE - h) / 2;
    karte11(x, y, w, h, 24);
    text_mitte(BREITE / 2, y + 100, 3, 40, S_TEXT_W, titel);
    { zeilen z = umbrechen(0, 26, satz, w - 64); for (int i = 0; i < z.n && i < 3; i++) text_mitte(BREITE / 2, y + 160 + i * 36, 0, 26, S_TEXT2, z.z[i]); }   /* 1.4: umbrechen statt abschneiden */
}
/* NEU 1.4 (da_Chris86 25.11.2026: "sind diese 2 Meldungen wirklich wichtig?"): beim Starten über die Kachel und nach dem Beenden kein Kasten
 * mit Text - nur das Startbild und eine ruhige, sich drehende Ladeanzeige (zeichnet weiter, solange sie steht) */
static void az_schirm_leise(void)
{
    SDL_Surface *sb = start_bild_holen();
    if (sb) { SDL_Rect r = { 0, 0, BREITE, HOEHE }; SDL_BlitSurface(sb, NULL, ziel, &r); }
    else hintergrund11();
    float cx = BREITE / 2.f, cy = HOEHE - 120.f, w = (float)(SDL_GetTicks() % 1200) * 6.2831853f / 1200.f;
    ring(cx, cy, 22.f, 4.f, 0x3B4A63);
    ring_bogen(cx, cy, 22.f, 4.f, w, 1.6f, 0xF2F6FF);
    Uint32 jetzt = SDL_GetTicks();
    if (!lauf_aktiv || (Sint32)(jetzt - lauf_naechst) < 0) lauf_naechst = jetzt;
    lauf_aktiv = true;
}
/* NEU 1.4 (da_Chris86 26.11.2026 07:05: "bei Beenden kommt immer noch dieser hässliche Ladebalken unten"): beim Beenden und
 * Deinstallieren nur das Startbild, ohne den drehenden Ring - der Ring bleibt nur beim Start der App */
static void az_schirm_ende(void)
{
    SDL_Surface *sb = start_bild_holen();
    if (sb) { SDL_Rect r = { 0, 0, BREITE, HOEHE }; SDL_BlitSurface(sb, NULL, ziel, &r); }
    else hintergrund11();
}
static void az_zeichnen_innen(void);
/* NEU 1.4: Schlüssel der sichtbaren Seite - wechselt er, blendet die App über. -1 = noch keine Daten */
static int az_schl_vorher = -1;
static int az_seite_schluessel(void)
{
    pthread_mutex_lock(&az_m); bool verb = az_verbunden; pthread_mutex_unlock(&az_m);
    if (!AZ || !verb) return -1;
    const cJSON *tv = az_o(AZ, "tv"); const char *s = az_s(tv, "s");
    unsigned h = 5381; for (const char *p = s; *p; p++) h = h * 33u + (unsigned char)*p;
    if (az_ist(s, "liste")) h = h * 33u + (unsigned)az_n(tv, "ber", 0);
    if (az_b(tv, "opt")) h ^= 0x40000u;
    if (az_b(tv, "dialog")) h ^= 0x80000u;
    return (int)(h & 0x7FFFFFFF);
}
/* NEU 1.4 (da_Chris86 23.11.2026: 60 Bilder pro Sekunde): Bildzeiten der App sammeln, alle 10 s als eine Zeile ins Protokoll des Hintergrunds */
static unsigned az_wechsel_n; static uint64_t az_aus_summe, az_aus_max;   /* NEU 1.4: Ausgabe aufs Bild (SDL_UpdateWindowSurface) */   /* NEU 1.4: wie oft der Seitenschlüssel wechselte (mit oder ohne Übergang) */
static unsigned az_tb_n; static uint64_t az_tb_summe, az_tb_max;   /* NEU 2.0 (27.12.2026): Tastendruck am Controller bis zum neuen Bild der TV-App */
static unsigned az_mb_n, az_mb_17, az_mb_33; static uint64_t az_mb_summe, az_mb_max, az_mb_seit;
static void az_befehl(const char *json);
static void az_bild_messen(uint64_t d)
{
    az_mb_n++; az_mb_summe += d; if (d > az_mb_max) az_mb_max = d; if (d > 17) az_mb_17++; if (d > 33) az_mb_33++;
    uint64_t t = mess_ms();
    if (!az_mb_seit) az_mb_seit = t;
    if (t - az_mb_seit < 10000) return;
    char j[420];
    snprintf(j, sizeof j, "{\"b\":\"zeit\",\"t\":\"Hintergrund %s, Glas %s; Wechsel %u, Uebergaenge %u/%u Bilder, Puffer %s; %u Bilder, Mittel %llu ms, max %llu ms, >17 ms %u, >33 ms %u; Ausgabe Mittel %llu ms, max %llu ms\"}",
             b11_hg ? "ok" : "fehlt", b11_unscharf_voll ? "ok" : "fehlt", az_wechsel_n, ueb_n, ueb_bilder, ueb_groesse ? "ok" : "fehlt",
             az_mb_n, (unsigned long long)(az_mb_summe / az_mb_n), (unsigned long long)az_mb_max, az_mb_17, az_mb_33,
             (unsigned long long)(az_aus_summe / az_mb_n), (unsigned long long)az_aus_max);
#ifdef PS5_APP
    {   /* NEU 1.4: Ausgabe aufgeteilt (ps5app_sdl.c): Umsortieren, Zwischenspeicher leeren, Warten auf den Bildwechsel - je Bild in 1/10 ms */
        extern uint64_t ps5app_us_kopie, ps5app_us_leeren, ps5app_us_warten, ps5app_n_ausgaben, ps5app_n_ohne_warten;
        uint64_t na = ps5app_n_ausgaben ? ps5app_n_ausgaben : 1;
        size_t l = strlen(j); if (l > 2) l -= 2;   /* vor dem Schluss \"} anhängen */
        snprintf(j + l, sizeof j - l, " (%llu Ausgaben, %llu ohne Warten: Kopie %llu, Leeren %llu, Warten %llu x0,1ms)\"}", (unsigned long long)na, (unsigned long long)ps5app_n_ohne_warten,
                 (unsigned long long)(ps5app_us_kopie / na / 100), (unsigned long long)(ps5app_us_leeren / na / 100), (unsigned long long)(ps5app_us_warten / na / 100));
        ps5app_us_kopie = ps5app_us_leeren = ps5app_us_warten = ps5app_n_ausgaben = ps5app_n_ohne_warten = 0;
    }
#endif   /* NEU 1.4 (PS5-Messung 23.11.2026: Uebergaenge 0) - Ursache sichtbar machen */
    az_befehl(j);
#ifdef VORSCHAU
    if (getenv("VORSCHAU_ZEIT")) { printf("VORSCHAU ZEIT %s\n", j); fflush(stdout); }   /* NEU 2.0: Bildzeiten auch in der PC-Vorschau sehen (dort gibt es kein Kernel-Protokoll) */
#endif
#if defined(ANZEIGE) && defined(PS5_APP)
    /* NEU 2.0 (.43 26.12.2026, Kacheln luden immer wieder nach): Bild-Speicher der App je 10 s - geholt vom Hintergrund, verworfen, entpackt (mit Zeit) */
    if (az_tb_n) {
        snprintf(j, sizeof j, "{\"b\":\"zeit\",\"t\":\"Tastendruck bis Bild: %u mal, Mittel %llu ms, max %llu ms\"}", az_tb_n, (unsigned long long)(az_tb_summe / az_tb_n), (unsigned long long)az_tb_max);
        az_befehl(j); az_tb_n = 0; az_tb_summe = az_tb_max = 0;
    }
    {   uint64_t bn = __atomic_exchange_n(&az_bz_n, 0, __ATOMIC_RELAXED), bs = __atomic_exchange_n(&az_bz_summe, 0, __ATOMIC_RELAXED), bm = __atomic_exchange_n(&az_bz_max, 0, __ATOMIC_RELAXED);
        if (bn) { snprintf(j, sizeof j, "{\"b\":\"zeit\",\"t\":\"Befehl an den Hintergrund: %llu mal, Mittel %llu ms, max %llu ms\"}", (unsigned long long)bn, (unsigned long long)(bs / bn), (unsigned long long)bm); az_befehl(j); }
    }
    snprintf(j, sizeof j, "{\"b\":\"zeit\",\"t\":\"Bilder: im Speicher %d, geholt %u, verworfen %u, entpackt %u (%u ms)\"}", kb_anzahl(), kb_z_geholt, kb_z_verworfen, kb_z_entpackt, kb_z_ms);
    az_befehl(j); kb_z_geholt = kb_z_verworfen = kb_z_entpackt = kb_z_ms = 0;
#endif
    az_mb_n = az_mb_17 = az_mb_33 = 0; az_mb_summe = az_mb_max = 0; az_aus_summe = az_aus_max = 0; az_mb_seit = t;
}
static void az_zeichnen(void)   /* NEU 1.4: die kurze Meldung zuletzt, über der Optionen-Tafel */
{
    kk_takt_ab = kk_takt;   /* F-041: kk_holen */
#ifdef PS5_APP
    kk_bild_ab = SDL_GetTicks(); kk_neu_n = 0;   /* NEU 2.0 (27.12.2026): kk_keine_zeit */
#endif
#ifdef GPU
    gz_beginn();   /* 2.0: neue Befehlsliste je Bild (wie zeichnen() in app.c) */
#endif
#if defined(PS5_APP) && defined(GPU)
    ak_anfang();
#endif
    kurz11_offen = false; az_zeichnen_innen(); kurz11_nachholen();
#if defined(PS5_APP) && defined(GPU)
    ak_ende();
#endif
}
static void az_zeichnen_innen(void)
{
    if (fa) arena_frei(fa);
    fa = arena_oberflaeche(arena_neu());
    rechteck(0, 0, BREITE, HOEHE, F_HG);
    lauf_aktiv = false;
    pthread_mutex_lock(&az_m); bool verb = az_verbunden; pthread_mutex_unlock(&az_m);
    /* NEU 1.4 (PS5-Test 25.11.2026 23:02: nach "Deinstallieren" zeigte die App noch "Einen Moment …" mit Protokoll und die Löschseite):
     * Deinstallieren bzw. Beenden läuft - nur noch die ruhige Anzeige; einzig ein FEHLER beim Deinstallieren wird wieder gezeigt */
    if (az_deinst_ende) {
        const cJSON *tv0 = AZ ? az_o(AZ, "tv") : NULL, *f0 = az_o(tv0, "fertig");
        if (verb && tv0 && az_ist(az_s(tv0, "s"), "fertig") && az_b(f0, "deinst") && az_b(f0, "fehler")) az_deinst_ende = false;
        else { az_schirm_ende(); return; }
    }
    if (!AZ || !verb) {
#ifdef PS5_APP
        /* NEU 1.4-2.0: die App hat die ELF selbst gestartet - bis zu 60 s warten, dass sie antwortet */
        if (!az_war_da && az_selbststart == AZ_SS_GESCHICKT && SDL_GetTicks() - az_selbststart_zeit < 60000) {
            az_schirm_leise();   /* 1.4 (da_Chris86 25.11.2026): statt "PS5 Cleanup wird gestartet …" */
            return;
        }
        if (!az_war_da && az_selbststart == AZ_SS_KEIN_LADER) {
            az_schirm_platzhalter(T("PS5 Cleanup nicht gestartet", "PS5 Cleanup not started"), T("Der ELF-Loader des Jailbreaks (Port 9021) antwortet nicht. Bitte die ELF selbst starten – danach geht es hier von selbst weiter. ○ schließt die App.", "The jailbreak's ELF loader (port 9021) does not answer. Please start the ELF yourself – the app then continues by itself. ○ closes the app."));
            return;
        }
#endif
        if (SDL_GetTicks() - az_start_zeit < 5000) az_schirm_leise();   /* 1.4: statt "Verbinde mit PS5 Cleanup …" */
        else if (az_weg_seit && !az_war_da) {   /* NEU 1.4 (da_Chris86 23.11.2026 17:11): ohne geladene ELF klar sagen, was fehlt - statt "antwortet nicht" */
#ifdef PS5_APP
            if (az_ss_info[0]) {   /* NEU 1.4-2.0: warum der Selbststart nicht geklappt hat - klein dazu */
                char z[400]; snprintf(z, sizeof z, "[%s] %s", az_ss_info, T("Bitte ELF starten. ○ schließt die App.", "Please start the ELF. ○ closes the app."));
                az_schirm_platzhalter(T("PS5 Cleanup nicht gestartet", "PS5 Cleanup not started"), z);
            } else
#endif
            az_schirm_platzhalter(T("PS5 Cleanup nicht gestartet", "PS5 Cleanup not started"), T("Bitte ELF starten. Danach geht es hier von selbst weiter. ○ schließt die App.", "Please start the ELF. The app then continues by itself. ○ closes the app."));
        }
        else if (az_weg_seit)   /* NEU 1.4: der Hintergrund lief schon und wurde beendet (z. B. mit "Beenden") - die App endet gleich mit (Hauptschleife),
                                 * bis dahin nur die ruhige Anzeige (da_Chris86 25.11.2026: "PS5 Cleanup läuft nicht mehr" kam beim Beenden) */
            az_schirm_ende();
        /* NEU 1.4 (PS5-Test 25.11.2026 22:56: nach ○ halten kurz "antwortet nicht", bevor die App sich schloss): die ersten 3 s ohne Antwort
         * nur die ruhige Anzeige - beendet sich der Hintergrund gerade, schließt die App in der Zeit von selbst */
        else if (az_war_da && az_verlust_seit && SDL_GetTicks() - az_verlust_seit < 3000) az_schirm_ende();
        else az_schirm_platzhalter(T("PS5 Cleanup antwortet nicht", "PS5 Cleanup does not respond"), T("○ schließt die App. Danach die Kachel noch einmal drücken oder die ELF neu laden.", "○ closes the app. Then press the tile again or load the ELF again."));
        return;
    }
    if (az_fremd()) {   /* Codex-Prüfung 372 (P1): z. B. Test-TV-App und löschender Hintergrund - nie bedienen */
        az_schirm_platzhalter(T("Andere Fassung im Hintergrund", "Different version in the background"),
                              T("Im Hintergrund läuft eine andere Fassung von PS5 Cleanup. PS5 neu starten, nur eine ELF laden. ○ schließt die App.", "A different version of PS5 Cleanup is running in the background. Restart the PS5, load only one ELF. ○ closes the app."));
        return;
    }
    const cJSON *tv = az_o(AZ, "tv");
    const char *s = az_s(tv, "s");
    fuss11_opt_app = az_b(tv, "opt");   /* NEU 1.4: unter dem offenen Options-Fenster keine blasse Fußleiste */
    if (az_b(tv, "si_offen")) { hintergrund11(); az_sicherung(tv); }   /* 1.9 (Umbau 19.12.): wie die ELF - "Sichern & Wiederherstellen" ist eine eigene Seite */
    else if (az_ist(s, "leise")) { az_deinst_ende = true; az_schirm_ende(); }   /* NEU 1.4: PS5 Cleanup beendet sich gleich - endet der Hintergrund, schließt die App sofort (statt "antwortet nicht") */
    else if (az_ist(s, "start") || az_ist(s, "suche") || az_ist(s, "nachher")) az_schirm_start(tv);
    else if (az_ist(s, "liste") && AZ_LISTE) az_schirm_liste(tv);
    else if (az_ist(s, "best")) az_schirm_best(tv);
    else if (az_ist(s, "frage")) az_schirm_frage(tv);
    else if (az_ist(s, "arbeit")) az_schirm_arbeit(tv);
    else if (az_ist(s, "loeschen")) az_schirm_loeschen(tv);
    else if (az_ist(s, "sichern")) az_schirm_sichern(tv);   /* NEU 1.9 */
    else if (az_ist(s, "fertig")) az_schirm_fertig(tv);
    else if (az_ist(s, "komplett")) az_schirm_komplett(tv);
    else if (az_ist(s, "rm")) az_schirm_rm(tv);
    else az_schirm_platzhalter(a_fmt(fa, "Seite \"%s\"", s), T("Diese Seite zeigt die TV-App noch nicht – bitte im Browser bedienen.", "The TV app does not show this page yet – please use the browser."));
    if (az_b(tv, "prot")) az_schirm_protokoll(tv);                    /* wie zeichnen(): über jeder Seite */
    if (az_o(tv, "fi")) az_schirm_fern_info(az_o(tv, "fi"));
}

/* ------------------------------------------------------------------ Tasten: an den Hintergrund, Halten mit Puls */
static const char *const AZ_TASTE[] = { "X", "KREIS", "QUADRAT", "DREIECK", "HOCH", "RUNTER", "LINKS", "RECHTS", "L1", "R1", "OPTIONS", "L2", "R2",
                                        "TOUCH" };   /* NEU 1.9 (Prüfung 683 P2-1): Touchpad = Sichern & Wiederherstellen */
#define AZ_TASTEN 14
static bool az_unten[AZ_TASTEN], az_geschluckt[AZ_TASTEN]; static Uint32 az_puls;
static int az_pad_nr[AZ_TASTEN];   /* Nummer der Frage, zu der gedrückt wurde (Codex-Prüfung 372: der Hintergrund nimmt nur Drücke zur laufenden Frage) */
/* NEU 1.4 (Flüssigkeit, da_Chris86 23.11.2026): Auf der Listenseite führt die TV-App die Markierung selbst - wie die Browser-Seite -,
 * statt bei jedem Druck den Hintergrund zu fragen und auf den neuen Stand zu warten (der Umweg, der ruckelte). SICHER: Angehakt wird nie
 * nach der Position, sondern über die feste Nummer ("wahl" i / "block" kopf) mit Listenprüfung "fg"; stimmt die Liste nicht mehr, lehnt der
 * Hintergrund ab. Der Fokus wird ihm zusätzlich per "mark" (nicht blockierend) gemeldet, nur damit Kasten und seine Markierung mitlaufen. */
static void az_lf_sync(void)   /* beim ersten Mal bzw. bei neuer Liste die Markierung vom Hintergrund übernehmen */
{
    const cJSON *tv = az_o(AZ, "tv"); int fg = az_n(AZ_LISTE, "fg", -1), lv = az_n(AZ_LISTE, "lv", -1);
    if (!az_lf_an || az_lf_fg != fg || az_lf_lv != lv) { az_lf_fb = az_n(tv, "ber", 0); az_lf_ab = az_n(tv, "mb", 0); az_lf_at = az_n(tv, "mt", -1); az_lf_fg = fg; az_lf_lv = lv; az_lf_an = true; }
}
static const cJSON *az_lf_bls(int *nb, int *k_aus)   /* Blöcke des aktuellen Bereichs + Bereichskennung k */
{
    const cJSON *tv = az_o(AZ, "tv"); const cJSON *si = az_o(tv, "sicht"); int sn = cJSON_GetArraySize(si);
    int fb = az_lf_fb >= 0 && az_lf_fb < sn ? az_lf_fb : 0;
    int k = fb < sn ? (int)cJSON_GetArrayItem(si, fb)->valuedouble : 1;
    if (k_aus) *k_aus = k;
    const cJSON *bls = az_o(az_bereich(k), "bl"); if (nb) *nb = cJSON_GetArraySize(bls); return bls;
}
static int az_lf_nt(const cJSON *bls, int b) { return cJSON_GetArraySize(az_o(cJSON_GetArrayItem(bls, b), "t")); }
static bool az_lf_mehr(const cJSON *bls, int b) { return az_lf_nt(bls, b) > 1; }
static void az_lf_mark(void)   /* dem Hintergrund die Markierung melden (nicht blockierend) - für den Kasten rechts */
{
    int nb = 0, k = 1; const cJSON *bls = az_lf_bls(&nb, &k);
    if (az_lf_ab < 0 || az_lf_ab >= nb) return;
    const cJSON *bl = cJSON_GetArrayItem(bls, az_lf_ab);
    int ke = az_n(bl, "kopf", -1), te = -1, ti = -1;
    if (az_lf_at >= 0 && az_lf_mehr(bls, az_lf_ab)) { ti = az_lf_at; te = az_t_e(cJSON_GetArrayItem(az_o(bl, "t"), az_lf_at)); }
    az_befehl(a_fmt(fa, "{\"b\":\"mark\",\"fg\":%d,\"be\":%d,\"bi\":%d,\"ti\":%d,\"ke\":%d,\"te\":%d}", az_n(AZ_LISTE, "fg", -1), az_lf_fb, az_lf_ab, ti, ke, te));
}
static bool az_lf_nav(int t)   /* wie taste_liste: Markierung lokal bewegen (al_schritt, Bereich/Seite, Teile ein/aus) */
{
    az_lf_sync();
    const cJSON *tv = az_o(AZ, "tv"); const cJSON *si = az_o(tv, "sicht"); int sn = cJSON_GetArraySize(si);
    int nb = 0, k = 1; const cJSON *bls = az_lf_bls(&nb, &k);
    if (az_lf_ab >= nb) az_lf_ab = nb > 0 ? nb - 1 : 0;
    if (az_lf_ab < 0) az_lf_ab = 0;
    if (az_lf_at >= 0 && (az_lf_ab >= nb || az_lf_at >= az_lf_nt(bls, az_lf_ab))) az_lf_at = -1;
    switch (t) {
    case T_HOCH:   if (az_lf_at >= 0) az_lf_at--; else if (az_lf_ab > 0) { az_lf_ab--; az_lf_at = -1; } break;
    case T_RUNTER: if (nb > 0 && az_lf_mehr(bls, az_lf_ab) && az_lf_at < az_lf_nt(bls, az_lf_ab) - 1) az_lf_at++;
                   else if (az_lf_ab < nb - 1) { az_lf_ab++; az_lf_at = -1; } break;
    case T_RECHTS: if (nb > 0 && az_lf_mehr(bls, az_lf_ab) && az_lf_at < 0) az_lf_at = 0; break;
    case T_LINKS:  if (az_lf_at >= 0) az_lf_at = -1; break;
    case T_L1: case T_R1: { int nf = az_lf_fb + (t == T_R1 ? 1 : -1); if (nf >= 0 && nf < sn && nf != az_lf_fb) { az_lf_fb = nf; az_lf_ab = 0; az_lf_at = -1; } break; }
    case T_L2: case T_R2: if (nb > 0) { az_lf_ab += t == T_R2 ? 6 : -6; if (az_lf_ab < 0) az_lf_ab = 0; if (az_lf_ab > nb - 1) az_lf_ab = nb - 1; az_lf_at = -1; } break;
    default: return false;
    }
    az_lf_mark(); return true;
}
/* NEU 2.0 (Effekte 5 und 6, da_Chris86 23.12.2026 21:50 "Ja, 1, 2, 3, 5 und 6"): Leuchtleiste nach Zustand und Vibration mit Gefühl.
 * Leuchtleiste: blau = nachschauen/auswählen, orange = endgültig weg (Bestätigen, Alles bereinigen, Löschen läuft; Ergebnis mit Fehler),
 * grün = fertig. Auf Zwischenseiten (Einen Moment, Rückfrage) bleibt die Farbe. Alle 5 s neu gesetzt - der Controller kann sich neu verbinden.
 * Vibration: kurzes Tippen beim Haken setzen, Klacken je gelöschtem Eintrag, ein weiches Summen bei "fertig". */
static void az_vibrieren(Uint16 gross, Uint16 klein, Uint32 ms)
{
#ifndef VORSCHAU
    if (pad) SDL_GameControllerRumble(pad, gross, klein, ms);
#else
    (void)gross; (void)klein; (void)ms;
#endif
}
static int az_ll_farbe = -1; static Uint32 az_ll_zeit; static int az_ll_nr = -1, az_ll_fertig;
static void az_controller_zustand(void)
{
    if (!pad || !AZ) return;
    const cJSON *tv = az_o(AZ, "tv"); const char *s = az_s(tv, "s");
    int f = az_ll_farbe < 0 ? 0 : az_ll_farbe;
    if (az_ist(s, "best") || az_ist(s, "komplett") || az_ist(s, "loeschen")) f = 1;
    else if (az_ist(s, "fertig")) f = az_b(az_o(tv, "fertig"), "fehler") ? 1 : 2;
    else if (!az_ist(s, "arbeit") && !az_ist(s, "frage") && !az_ist(s, "leise")) f = 0;
    Uint32 j = SDL_GetTicks();
    if (f != az_ll_farbe || j - az_ll_zeit >= 5000) {
        static const Uint8 F[3][3] = { { 0x2F, 0x6F, 0xDB }, { 0xFF, 0x6A, 0x00 }, { 0x00, 0xC8, 0x50 } };
        SDL_GameControllerSetLED(pad, F[f][0], F[f][1], F[f][2]);
        az_ll_farbe = f; az_ll_zeit = j ? j : 1;
    }
    if (az_ist(s, "loeschen")) {   /* Klacken je gelöschtem Eintrag - höchstens alle 120 ms */
        static Uint32 kl;
        int nr = az_n(az_o(tv, "lo"), "nr", 0);
        if (az_ll_nr >= 0 && nr > az_ll_nr && j - kl >= 120) { az_vibrieren(0x5000, 0xC000, 35); kl = j; }
        az_ll_nr = nr;
    } else az_ll_nr = -1;
    bool fe = az_ist(s, "fertig");
    if (fe && !az_ll_fertig) { if (az_b(az_o(tv, "fertig"), "fehler")) az_vibrieren(0xA000, 0, 150); else az_vibrieren(0x7000, 0x7000, 220); }
    az_ll_fertig = fe;
}
static bool az_lf_x(void)   /* ✕: anhaken über die feste Nummer (Teil) bzw. den Block (Kopf), mit Listenprüfung fg */
{
    az_lf_sync();
    int fg = az_n(AZ_LISTE, "fg", -1), nb = 0, k = 1; const cJSON *bls = az_lf_bls(&nb, &k);
    if (az_lf_ab < 0 || az_lf_ab >= nb) return true;   /* Codex 533: auf der Listenseite schlucken, nie als roher pad-Befehl ohne fg weitergeben */
    const cJSON *bl = cJSON_GetArrayItem(bls, az_lf_ab);
    if (az_lf_at >= 0 && az_lf_mehr(bls, az_lf_ab))
        az_befehl(a_fmt(fa, "{\"b\":\"wahl\",\"fg\":%d,\"i\":%d}", fg, az_t_e(cJSON_GetArrayItem(az_o(bl, "t"), az_lf_at))));
    else
        az_befehl(a_fmt(fa, "{\"b\":\"block\",\"fg\":%d,\"k\":%d,\"kopf\":%d}", fg, k, az_n(bl, "kopf", -1)));
    az_vibrieren(0, 0xB000, 45);   /* NEU 2.0: kurzes Tippen beim Haken */
    return true;
}
static bool az_lf_bereich(void)   /* △: alle an/aus im Bereich */
{
    az_lf_sync(); int nb = 0, k = 1; az_lf_bls(&nb, &k);
    az_befehl(a_fmt(fa, "{\"b\":\"bereich\",\"fg\":%d,\"k\":%d}", az_n(AZ_LISTE, "fg", -1), k)); return true;
}
static bool az_lf_seite(void) { const cJSON *tv = az_o(AZ, "tv"); return az_ist(az_s(tv, "s"), "liste") && !az_o(AZ_LISTE, "reiter") && !az_b(tv, "opt") && !az_b(tv, "prot") && !az_o(tv, "fi")
                                                             && !az_b(tv, "si_offen"); }   /* Prüfung 684 (A): über der Tafel "Sichern & Wiederherstellen" gehen die Tasten an sie */
static bool az_lf_taste(int t)   /* true = lokal behandelt (Listenseite) */
{
    if (!az_lf_seite()) return false;
    switch (t) {
    case T_HOCH: case T_RUNTER: case T_LINKS: case T_RECHTS: case T_L1: case T_R1: case T_L2: case T_R2: return az_lf_nav(t);
    case T_X: return az_lf_x();
    case T_DREIECK: return az_lf_bereich();
    default: return false;
    }
}
static void az_pad(int t, bool ab)
{
    if (t < 0 || t >= AZ_TASTEN) return;
    pthread_mutex_lock(&az_m); bool v = az_verbunden; pthread_mutex_unlock(&az_m);
    if (!ab) {   /* Loslassen gilt immer - auch ohne Verbindung (Codex-Prüfung 372, P1): danach nie weiter "gehalten" melden */
        bool war = az_unten[t]; az_unten[t] = false;
        if (az_geschluckt[t]) { az_geschluckt[t] = false; return; }
        if (war) az_befehl(a_fmt(fa, "{\"b\":\"pad\",\"t\":\"%s\",\"ab\":false,\"nr\":%d}", AZ_TASTE[t], az_pad_nr[t]));
        neu_zeichnen();
        return;
    }
    if (!v || !AZ || az_fremd()) { if (t == T_KREIS) laeuft = false; return; }               /* keine Verbindung oder andere Fassung: ○ schließt die App */
    if (tastatur_offen) return;                                                              /* Sonys Tastatur ist offen */
    if (az_tastatur_noetig(t)) { az_geschluckt[t] = true; az_tipp_auf(); return; }           /* die Tastatur öffnet die TV-App selbst */
    az_unten[t] = true; az_pad_nr[t] = az_n(az_o(AZ, "frage"), "nr", 0);
    {   /* wie taste(): die gedrückte Taste leuchtet kurz auf (hier, ohne auf den Hintergrund zu warten) */
        int k = -1; leucht_lr = -1;
        switch (t) {
        case T_X: k = KN_X; break; case T_KREIS: k = KN_O; break; case T_DREIECK: k = KN_DREIECK; break; case T_QUADRAT: k = KN_QUADRAT; break;
        case T_OPTIONS: k = KN_OPT; break; case T_HOCH: case T_RUNTER: k = KN_HOCHRUNTER; break; case T_LINKS: case T_RECHTS: k = KN_LINKSRECHTS; break;
        case T_L1: k = KN_L1R1; leucht_lr = 0; break; case T_R1: k = KN_R1; leucht_lr = 1; break;
        default: break;
        }
        if (k >= 0 && t != T_KREIS) { leucht_k = (knopfart)k; leucht_bis = SDL_GetTicks() + 250; if (!leucht_bis) leucht_bis = 1; }
    }
    if (az_lf_taste(t)) { az_geschluckt[t] = true; neu_zeichnen(); return; }   /* NEU 1.4: Listenseite lokal - kein Umweg ueber den Hintergrund */
    {   /* Prüfung TB1 (27.12.2026): geöffnete Kachel, deren markierte Zeile die TV-App nicht zeigt (nicht in den Daten) - ✕ nicht weitergeben,
         * sonst hakte der Hintergrund eine Zeile an, die niemand sieht */
        const cJSON *tv1 = az_o(AZ, "tv");
        if (t == T_X && az_ist(az_s(tv1, "s"), "liste") && !az_b(tv1, "opt") && !az_b(tv1, "prot") && !az_o(tv1, "fi") && !az_b(tv1, "si_offen") && az_s(tv1, "ro")[0] && cJSON_IsArray(az_o(tv1, "rtt")) && !az_rt_mk(tv1)) { az_geschluckt[t] = true; neu_zeichnen(); return; }
    }
    az_opt_bewegen(t);   /* NEU 1.8: Optionsmenü - Markierung sofort, der Tastendruck geht trotzdem an den Hintergrund */
    /* NEU 1.4 (PS5-Test da_Chris86 25.11.2026 22:20: nach "Deinstallieren" kam "PS5 Cleanup antwortet nicht"): ✕ auf "Deinstallieren" - ab jetzt
     * nur noch die ruhige Anzeige, und endet der Hintergrund, schließt die App sofort (der Nutzer landet auf dem Startbildschirm) */
    { const cJSON *tv0 = az_o(AZ, "tv");
      if (t == T_X && az_ist(az_s(tv0, "s"), "frage") && az_b(az_o(AZ, "frage"), "deinst") && az_n(tv0, "df", 0) == 1) az_deinst_ende = true; }
    __atomic_store_n(&az_zm_taste, mess_ms(), __ATOMIC_RELEASE);
    az_befehl(a_fmt(fa, "{\"b\":\"pad\",\"t\":\"%s\",\"ab\":true,\"nr\":%d}", AZ_TASTE[t], az_pad_nr[t]));
    { uint64_t ta = __atomic_load_n(&az_zm_taste, __ATOMIC_ACQUIRE); if (ta) ZM("ZEIT tv: Taste senden %llu ms\n", (unsigned long long)(mess_ms() - ta)); }
    neu_zeichnen();
}
static void az_puls_senden(void)   /* solange ✕ oder ○ gehalten wird: alle 150 ms melden (sonst lässt der Hintergrund los) */
{
    if (SDL_GetTicks() - az_puls < 150) return;
    az_puls = SDL_GetTicks();
    pthread_mutex_lock(&az_m); bool v = az_verbunden; pthread_mutex_unlock(&az_m);
    if (!v) return;   /* Codex-Prüfung 372: ohne Verbindung kein Puls - der Hintergrund lässt dann nach 400 ms los */
    char b[96];
    if (az_unten[T_X]) { snprintf(b, sizeof b, "{\"b\":\"pad\",\"t\":\"X\",\"halt\":true,\"nr\":%d}", az_pad_nr[T_X]); az_befehl(b); }
    if (az_unten[T_KREIS]) { snprintf(b, sizeof b, "{\"b\":\"pad\",\"t\":\"KREIS\",\"halt\":true,\"nr\":%d}", az_pad_nr[T_KREIS]); az_befehl(b); }
}

/* ------------------------------------------------------------------ Bilder und Videos für den Hintergrund löschen (Plan S5)
 * Sonys Löschdienst geht nur in einer App. Der Hintergrund legt den Aufruf als Auftrag in den Zustand ("md"); die TV-App meldet "an", ruft
 * Sonys Dienst (plattform_md_ausfuehren) in einem eigenen Faden und meldet das Ergebnis. Jeder Auftrag nur einmal (Nummer). */
static int az_md_an, az_md_lauf;   /* zuletzt abgeholter bzw. ausgeführter Auftrag */
static char az_kennung[24];            /* Kennung dieser TV-App (Codex-Prüfung 372: ausgeführt wird nur, was der Hintergrund ihr zugeteilt hat) */
typedef struct { int nr; char db[600]; } az_md_t;
static void *az_md_faden(void *x)
{
    az_md_t *m = x; char g[200] = "";
    int e = plattform_md_ausfuehren(m->db, g, sizeof g);
    cJSON *j = cJSON_CreateObject(); cJSON_AddStringToObject(j, "b", "md"); cJSON_AddStringToObject(j, "st", "fertig"); cJSON_AddNumberToObject(j, "nr", m->nr); cJSON_AddStringToObject(j, "wer", az_kennung);
    cJSON_AddNumberToObject(j, "e", e); cJSON_AddStringToObject(j, "g", g);
    char *t = cJSON_PrintUnformatted(j); cJSON_Delete(j);
    if (t) { az_befehl(t); free(t); }
    printf("PS5 Cleanup (TV-App): Mediengalerie %s -> %d (%s)\n", m->db, e, g);
    free(m); return NULL;
}
static void az_md_pruefen(void)   /* aus der Hauptschleife, nach az_uebernehmen: erst abholen ("an"), ausführen erst, wenn der Hintergrund ihn dieser TV-App zuteilt */
{
    const cJSON *m = az_o(AZ, "md"); int nr = az_n(m, "nr", 0); const char *db = az_s(m, "db");
    if (!m || !db[0] || az_fremd()) return;
    if (!az_kennung[0]) snprintf(az_kennung, sizeof az_kennung, "tv%08x%08x", (unsigned)time(NULL), (unsigned)SDL_GetTicks() ^ (unsigned)(uintptr_t)&az_kennung);
    if (!az_b(m, "an")) {
        if (nr > az_md_an) { az_md_an = nr; az_befehl(a_fmt(fa, "{\"b\":\"md\",\"st\":\"an\",\"nr\":%d,\"wer\":\"%s\"}", nr, az_kennung)); }
        return;
    }
    if (nr != az_md_an || nr <= az_md_lauf || !az_ist(az_s(m, "wer"), az_kennung)) return;
    az_md_lauf = nr;
    az_md_t *x = calloc(1, sizeof *x); pthread_t th;
    if (!x) return;
    x->nr = nr; snprintf(x->db, sizeof x->db, "%s", db);
    if (pthread_create(&th, NULL, az_md_faden, x) == 0) pthread_detach(th);
    else { free(x); az_befehl(a_fmt(fa, "{\"b\":\"md\",\"st\":\"fertig\",\"nr\":%d,\"wer\":\"%s\",\"e\":-1,\"g\":\"kein Faden frei\"}", nr, az_kennung)); }
}
static Uint32 az_lebt;   /* Lebenszeichen an den Hintergrund: jede Sekunde (er gibt Aufträge nur, solange die TV-App da ist) */
#if defined(PS5_APP)
/* NEU 1.6 (PS5-Test da_Chris86 06.12.2026: App-Anzeige stürzte mit "abort is called" ab, im Protokoll stand nichts): alle 30 s ihr
 * Speicherstand ins Kernel-Protokoll des Hintergrunds; geht der Speicher trotzdem aus, meldet sie das vor dem Abbruch (Protokoll + Stick). */
#ifdef GPU
void app_heap_text(char *z, size_t n);   /* gpu_laufzeit/app_heap.c */
#endif
static void az_speicher_text(char *z, size_t n)
{
    snprintf(z, n, "Arena %zu KB (Spitze %zu KB), mmap %zu KB, Kachelbilder %d", basis_speicher_belegt() / 1024, basis_speicher_spitze() / 1024,
             __atomic_load_n(&gross_mmap_bytes, __ATOMIC_RELAXED) / 1024, kb_anzahl());
#ifdef GPU   /* NEU 2.0 (27.12.2026, F-020) */
    size_t l = strlen(z); if (l + 4 < n) { memcpy(z + l, ", ", 3); app_heap_text(z + l + 2, n - l - 2); }
#endif
}
/* NEU 1.9 (Rückmeldung #2209): Arena-Block vom System, wenn der normale Speicher der App voll ist (basis.c a_hole) */
static void *az_block_holen(size_t n)
{
    void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return NULL;
    __atomic_add_fetch(&gross_mmap_bytes, n, __ATOMIC_RELAXED);
    return p;
}
static void az_block_frei(void *p, size_t n) { __atomic_sub_fetch(&gross_mmap_bytes, n, __ATOMIC_RELAXED); munmap(p, n); }
static void az_kein_speicher(size_t n)
{
    static char z[200], j[360];
    az_speicher_text(z, sizeof z);
    snprintf(j, sizeof j, "{\"b\":\"app_fehler\",\"t\":\"kein Arbeitsspeicher mehr (%zu Byte gesucht) - %s\"}", n, z);
    int st = 0;
    if (az_schl[0]) { char p[64], *b = NULL; snprintf(p, sizeof p, "/befehl?k=%s", az_schl); st = az_http("POST", p, j, &b, NULL, 2000); free(b); }
    /* Codex 613 (P3): nur sagen, was sicher ist - ob der Stick-Speicher geklappt hat, steht dann im Protokoll */
    plattform_melden(st == 200 ? (SP_EN ? "PS5 Cleanup (app): out of memory - the app closes. The background keeps working and has noted it in its log (saved on the USB drive if one is plugged in)."
                                        : "PS5 Cleanup (App): kein Arbeitsspeicher mehr - die App schließt sich. Der Hintergrund arbeitet weiter und hat es im Protokoll vermerkt (auf dem USB-Stick, falls einer steckt).")
                               : (SP_EN ? "PS5 Cleanup (app): out of memory - the app closes. The background could not be told; please save the log via the browser (port 9100)."
                                        : "PS5 Cleanup (App): kein Arbeitsspeicher mehr - die App schließt sich. Der Hintergrund ließ sich nicht benachrichtigen; bitte das Protokoll über den Browser (Port 9100) sichern."));
}
#endif
static void az_lebenszeichen(void)
{
    if (SDL_GetTicks() - az_lebt < 1000) return;
    az_lebt = SDL_GetTicks(); az_befehl(strcmp(kennz11(), "ELF") ? "{\"b\":\"tv\"}" : "{\"b\":\"tv\",\"elf\":true}");   /* NEU 1.8: ELF-Oberfläche */
#if defined(PS5_APP)
    static Uint32 sp_zuletzt;
    if (!sp_zuletzt || SDL_GetTicks() - sp_zuletzt >= 30000) {
        sp_zuletzt = SDL_GetTicks(); char z[420]; az_speicher_text(z, sizeof z);
        { extern void ps5app_pad_text(char *z, size_t n); size_t l = strlen(z); ps5app_pad_text(z + l, sizeof z - l); }   /* NEU 1.8 */
        az_befehl(a_fmt(fa, "{\"b\":\"app_speicher\",\"t\":\"%s\"}", z));
    }
    /* NEU 2.0 (Arbeitsplan Punkt 9 a): hat die App die ELF selbst gestartet, steht im Protokoll, woher sie sie nahm (/app0 oder der Ordner der
     * App) - so zeigt jede Rückmeldung, ob /app0 auf dieser Firmware lesbar ist. Nur Pfade und Fehlernummern, Anführungszeichen entfernt. */
    static bool ss_gemeldet;
    if (!ss_gemeldet && az_schl[0] && az_selbststart == AZ_SS_GESCHICKT && az_ss_info[0]) {   /* erst mit Schlüssel - az_befehl verwirft sonst still */
        ss_gemeldet = true; char z[480]; size_t n = 0;
        for (const char *q = az_ss_info; *q && n + 1 < sizeof z; q++) { unsigned char c = (unsigned char)*q; z[n++] = (c >= 32 && c < 127 && c != '"' && c != '\\') ? (char)c : '?'; }
        z[n] = 0;
        az_befehl(a_fmt(fa, "{\"b\":\"app_start\",\"t\":\"%s\"}", z));
    }
#endif
}

#ifdef VORSCHAU
/* PC-Vorschau: Ablauf aus einer Datei (wie skript_schritt) - TASTE, HALTE/LASSE, WARTE, WARTESEITE <s>, BILD, ENDE */
/* NEU 1.8 (Gesamttest 11.12.2026 23:30: Szene "loeschen" hing unter voller Last): eine Taste geht über den Sende-Faden an den Hintergrund,
 * der neue Stand kommt später zurück. Feste Pausen reichten unter Last nicht - die nächste Taste traf noch die alte Seite (z. B. die
 * Listenseite, die Pfeiltasten selbst behandelt, statt des Menüs). Jetzt: bis der Befehl abgeschickt ist und danach ein neuer Stand
 * angekommen ist (höchstens 5 s bzw. 1,5 s - ändert ein Befehl nichts, kommt kein neuer Stand). Nur in der PC-Vorschau. */
static bool az_st_warte, az_st_nr_da; static unsigned az_st_nr; static Uint32 az_st_bis, az_st_bis2;
static void az_skript_schritt(void)
{
    if (!skript || SDL_GetTicks() < skript_warte) return;
    if (az_st_warte) {
        Uint32 jetzt = SDL_GetTicks();
        pthread_mutex_lock(&az_sende_m); bool frei = !az_sende_n && !az_sende_laufend; pthread_mutex_unlock(&az_sende_m);
        if (!frei && jetzt < az_st_bis) { skript_warte = jetzt + 20; return; }
        pthread_mutex_lock(&az_m); unsigned n = az_stand_nr; pthread_mutex_unlock(&az_m);
        if (!az_st_nr_da) { az_st_nr = n; az_st_nr_da = true; az_st_bis2 = jetzt + 1500; skript_warte = jetzt + 20; return; }
        if (n == az_st_nr && jetzt < az_st_bis2) { skript_warte = jetzt + 20; return; }
        az_st_warte = false; az_uebernehmen();
    }
    char z[512];
    for (;;) {
        if (!fgets(z, sizeof z, skript)) { fclose(skript); skript = NULL; laeuft = false; return; }
        size_t l = strlen(z); while (l && (z[l - 1] == '\n' || z[l - 1] == '\r')) z[--l] = 0;
        if (!l || z[0] == '#') continue;
        if (!strncmp(z, "TASTE ", 6)) {   /* 1.9: Skript nennt die Taste im Ablauf - az_pad spiegelt wie am Controller, hier vorab zurück */
            int t = tasten_name(z + 6); unsigned g0 = az_gesendet; az_pad(t, true); az_pad(t, false); skript_warte = SDL_GetTicks() + 120;
            if (az_gesendet != g0) { az_st_warte = true; az_st_nr_da = false; az_st_bis = SDL_GetTicks() + 5000; }
            return;
        }
        if (!strncmp(z, "HALTE ", 6)) { az_pad(tasten_name(z + 6), true); skript_warte = SDL_GetTicks() + 60; return; }
        if (!strncmp(z, "LASSE ", 6)) { az_pad(tasten_name(z + 6), false); skript_warte = SDL_GetTicks() + 60; return; }
        if (!strncmp(z, "WARTE ", 6)) { skript_warte = SDL_GetTicks() + (Uint32)atoi(z + 6); return; }
        if (!strncmp(z, "WARTESEITE ", 11)) {   /* bis der Hintergrund diese Seite meldet */
            az_uebernehmen();
            if (!AZ || !az_ist(az_s(az_o(AZ, "tv"), "s"), z + 11)) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; }
            continue;
        }
        if (!strncmp(z, "BILD ", 5)) {
            az_uebernehmen(); az_zeichnen();
            char p[512]; snprintf(p, sizeof p, "%s.bmp", z + 5); ziel_speichern_bmp(p); printf("VORSCHAU Bild %s\n", p);
            return;
        }
        if (!strncmp(z, "TEXT ", 5)) {   /* wie Sonys Tastatur: "TEXT @WORT" = LÖSCHEN/DELETE, "TEXT @KLEIN" = klein (falsch) */
            az_uebernehmen(); az_tipp_nr = az_n(az_o(AZ, "frage"), "nr", -1);
            snprintf(az_tipp, sizeof az_tipp, "%.63s", !strcmp(z + 5, "@WORT") ? T("LÖSCHEN", "DELETE") : !strcmp(z + 5, "@KLEIN") ? T("löschen", "delete") : z + 5);
            tastatur_offen = false; az_tipp_senden(true); skript_warte = SDL_GetTicks() + 300; return;
        }
        if (!strncmp(z, "DATEI ", 6)) { FILE *d = fopen(z + 6, "w"); if (d) fclose(d); continue; }   /* Zeichen an ein zweites Skript (Bildvergleich) */
        if (!strncmp(z, "WARTEDATEI ", 11)) {   /* NEU 2.0 (Prüfung 751 Nr. 6): bis der Hintergrund sein Bild und seine Daten hat - erst dann die nächste Taste */
            struct stat st;
            if (stat(z + 11, &st) != 0) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; }
            continue;
        }
        if (!strcmp(z, "ENDE")) { laeuft = false; return; }
    }
}
#endif
/* ------------------------------------------------------------------ Hauptschleife der TV-App */
#ifdef TV_TEST
#include "tvbild_test.h"   /* nur Testfassung: das gezeichnete Bild an den Test-PC */
#endif
static int anzeige_programm(void)
{
#ifdef PS5_APP
    /* NEU 1.4 (da_Chris86 25.11.2026: "der User soll die App nicht benutzen können", während im Hintergrund deinstalliert wird): die Marke
     * legt der Hintergrund beim Deinstallieren in den App-Ordner (app.c deinst_marke_setzen) - dann startet die App gar nicht erst und
     * schickt auch keine ELF; die Marke geht mit dem App-Ordner (start/app_kachel.c) */
    { struct stat st; if (stat(AZ_APP_ORT "/.ps5cleanup_deinst", &st) == 0) { printf("PS5 Cleanup (TV-App): wird gerade deinstalliert - die App startet nicht\n"); return 0; } }
#endif
#if defined(PS5_APP)
    basis_speicher_frei = kb_freigeben; basis_kein_speicher = az_kein_speicher;   /* NEU 1.6 */
    basis_block_holen = az_block_holen; basis_block_frei = az_block_frei;   /* NEU 1.9 (#2209) */
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) { printf("PS5 Cleanup: SDL_Init: %s\n", SDL_GetError()); return 1; }
    fenster = SDL_CreateWindow(FENSTER_TITEL, 0, 0, BREITE, HOEHE, 0);
    if (!fenster) { printf("PS5 Cleanup: SDL_CreateWindow: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    ziel = SDL_GetWindowSurface(fenster);
    if (!ziel) { printf("PS5 Cleanup: SDL_GetWindowSurface: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    stbtt_InitFont(&font[4], schrift_normal, stbtt_GetFontOffsetForIndex(schrift_normal, 0));
    stbtt_InitFont(&font[5], schrift_fett, stbtt_GetFontOffsetForIndex(schrift_fett, 0));
    if (!stbtt_InitFont(&font[0], schrift_inter, 0)) font[0] = font[4];
    if (!stbtt_InitFont(&font[1], schrift_inter_fett, 0)) font[1] = font[5];
    if (!stbtt_InitFont(&font[2], schrift_inter_halb, 0)) font[2] = font[0];
    if (!stbtt_InitFont(&font[3], schrift_inter_extra, 0)) font[3] = font[1];
#ifdef GPU   /* NEU 2.0: Grafikchip wie in programm() (app.c) - vor stil11_laden, das Bilder auf den Grafikchip legt */
    if (!plattform_gpu_start()) { printf("PS5 Cleanup: Grafikchip: kein GL-Kontext\n"); SDL_Quit(); return 1; }
    { float sk = plattform_gpu_skala(); if (!gz_start(BREITE, HOEHE, (int)(BREITE * sk + .5f), (int)(HOEHE * sk + .5f), glyph_hoch)) {
        printf("PS5 Cleanup: Grafikchip: %s\n", gz_fehler()); plattform_protokoll_zeile(gz_fehler()); SDL_Quit(); return 1; } }
#ifdef PS5_APP
    gz_direkt(true);   /* Konsole: direkt auf den Bildschirm zeichnen (siehe gpu_zeichnen.c) */
#endif
#endif
    logo_laden();
    pad_oeffnen();
    sp_setzen(plattform_englisch() ? sp_aus_kuerzel(plattform_sprache_kuerzel()) : SP_DE);   /* NEU 1.5 */
    /* NEU 1.4 (da_Chris86 23.11.2026 15:32: "in der App fehlt der Hintergrund"): Hintergrundbild und Milchglas zuerst laden - danach erst
     * holt sich der Übergang seinen Speicher (ueb_bereit). Vorher kam der Übergang beim ersten Bild zuerst und für das Bild reichte es nicht mehr. */
    stil11_laden();
    {   const char *h = getenv("PS5C_HINTERGRUND_ADRESSE");   /* PC-Vorschau: "127.0.0.1:9101" */
        if (h && h[0]) { const char *dp = strrchr(h, ':'); snprintf(az_host, sizeof az_host, "%.*s", dp ? (int)(dp - h) : (int)strlen(h), h); if (dp) az_port = atoi(dp + 1); } }
    az_start_zeit = SDL_GetTicks();
    pthread_t th; pthread_create(&th, NULL, az_faden, NULL); pthread_detach(th);
    Uint32 bild_zeit_az = 0;
    neu_zeichnen();
#ifdef TV_TEST
    tvb_starten();
#endif
    while (laeuft) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: laeuft = false; break;
            case SDL_CONTROLLERDEVICEADDED: pad_oeffnen(); neu_zeichnen(); break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                    SDL_GameControllerClose(pad); pad = NULL;
                    for (int t = 0; t < AZ_TASTEN; t++) if (az_unten[t]) az_pad(t, false);   /* Controller weg: alles losgelassen */
                }
                neu_zeichnen(); break;
            case SDL_CONTROLLERBUTTONDOWN: az_pad(tastennr(e.cbutton.button), true); break;
            case SDL_CONTROLLERBUTTONUP: az_pad(tastennr(e.cbutton.button), false); break;
            case SDL_CONTROLLERAXISMOTION: {   /* L2/R2 wie in programm() */
                static bool gedrueckt[2];
                int i = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 0 : e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? 1 : -1;
                if (i < 0) break;
                if (!gedrueckt[i] && e.caxis.value > 20000) { gedrueckt[i] = true; az_pad(i ? T_R2 : T_L2, true); }
                else if (gedrueckt[i] && e.caxis.value < 8000) { gedrueckt[i] = false; az_pad(i ? T_R2 : T_L2, false); }
                break;
            }
#ifdef VORSCHAU
            case SDL_KEYDOWN: case SDL_KEYUP: {   /* nur zum Testen am PC */
                if (e.key.repeat) break;
                int t = -1;
                switch (e.key.keysym.sym) {
                case SDLK_RETURN: t = T_X; break; case SDLK_ESCAPE: t = T_KREIS; break; case SDLK_s: t = T_QUADRAT; break; case SDLK_t: t = T_DREIECK; break;
                case SDLK_o: t = T_OPTIONS; break; case SDLK_UP: t = T_HOCH; break; case SDLK_DOWN: t = T_RUNTER; break; case SDLK_LEFT: t = T_LINKS; break; case SDLK_RIGHT: t = T_RECHTS; break;
                default: break;
                }
                if (t >= 0) az_pad(t, e.type == SDL_KEYDOWN);
                break;
            }
#endif
            case SDL_TEXTINPUT:
                if (tastatur_offen) { strncat(az_tipp, e.text.text, sizeof az_tipp - strlen(az_tipp) - 1); az_tipp_senden(false); neu_zeichnen(); }
                break;
            default: break;
            }
        }
        az_tipp_pruefen();
        if (az_kurz_bis && (Sint32)(SDL_GetTicks() - az_kurz_bis) >= 0) { az_kurz_bis = 0; if (!az_o(AZ, "hinweis")) hinweis_bis = 0; neu_zeichnen(); }
#ifdef VORSCHAU
        az_skript_schritt();
#endif
        az_puls_senden();
        az_lebenszeichen();
        if (az_war_da && az_weg_seit && (az_deinst_ende || SDL_GetTicks() - az_weg_seit > 2000)) {   /* der Hintergrund ist beendet (Beenden, Neu starten, Selbstentfernung): die App auch */
            printf("PS5 Cleanup (TV-App): der Hintergrund lauscht nicht mehr - die App endet\n"); laeuft = false;
        }
        { static bool hinweis5; if (!hinweis5 && SDL_GetTicks() - az_start_zeit >= 5000) { hinweis5 = true; neu_zeichnen(); } }
        if (az_uebernehmen()) neu_zeichnen();
        az_md_pruefen();
        az_controller_zustand();   /* NEU 2.0: Leuchtleiste, Vibration */
#if defined(PS5_APP) && defined(GPU)
        ak_holen();
#endif
        Uint32 jetzt = SDL_GetTicks();
        /* NEU 1.4 (PS5-Messung 23.11.2026: ein Bild der App braucht jetzt meist 9-15 ms + 3 ms Ausgabe): Bewegung mit bis zu 60 Bildern/s
         * statt 30 (Halten, Laufschrift) bzw. 16 (Arbeits-Seiten) - die Bewegung rechnet nach der Zeit, sie wird nur feiner, nicht schneller */
        if ((kreis_seit || az_x_seit) && jetzt - bild_zeit_az >= 16) neu_zeichnen();
        if (leucht_bis && (Sint32)(jetzt - leucht_bis) >= 0) { leucht_bis = 0; neu_zeichnen(); }
        if (lauf_aktiv && (Sint32)(jetzt - lauf_naechst) >= 0 && jetzt - bild_zeit_az >= 16) neu_zeichnen();   /* Laufschrift, Ringe (wie programm()) */
        {   /* NEU 2.0 (.43 26.12.2026 22:26: "extrem verzögert, das Steuerkreuz hängt" - klog: 142 Bilder in 13 s, je ~51 ms): solange das Zurückholen auf die
             * Auswahl wartet, gilt der Hintergrund als beschäftigt - die TV-App zeichnete die Seite "Sichern & Wiederherstellen" darum alle 33 ms neu, die Tasten
             * stauten sich. Wie die ELF (vorschau_hauptschleife.c, 1.9 ARBEITSPLAN_1.9 Z.25): auf dieser Seite höchstens alle 250 ms, bei einer Frage gar nicht */
            const cJSON *tvb = AZ ? az_o(AZ, "tv") : NULL; bool si_seite = tvb && az_b(tvb, "si_offen"), frage = tvb && az_b(tvb, "dialog");
            if (G.beschaeftigt && !frage && jetzt - bild_zeit_az >= (si_seite ? 250u : 33u)) neu_zeichnen();   /* Arbeits-Seiten: Balken, Zeit */
        }
        if (AZ && az_ist(az_s(az_o(AZ, "tv"), "s"), "suche") && jetzt - bild_zeit_az >= 500) neu_zeichnen();   /* "Wusstest du?" wechselt */
        bool arbeit_halten = false;
        {   /* NEU 1.4 (da_Chris86 25.11.2026: beim "Weiter zum Löschen" blitzte die Seite "Einen Moment" halb durchsichtig über der Liste auf):
             * die Arbeitsseite erst nach 0,5 s - was schneller fertig ist, wechselt ruhig von der alten Seite zur neuen (das alte Bild bleibt stehen) */
            const cJSON *tvh = AZ ? az_o(AZ, "tv") : NULL;
            arbeit_halten = tvh && az_ist(az_s(tvh, "s"), "arbeit") && az_schl_vorher >= 0 && az_arbeit_seit && SDL_GetTicks() - az_arbeit_seit < 500
                            && az_seite_schluessel() != az_schl_vorher;
        }
        if (!arbeit_halten && __atomic_exchange_n(&G.neu, false, __ATOMIC_ACQ_REL)) {
            uint64_t za = mess_ms();
            /* NEU 1.4 (da_Chris86 23.11.2026: "flüssiger, ruckelfreier Übergang in der App"): weich überblenden wie die ELF-Oberfläche,
             * wenn Seite, Bereich der Liste oder Optionen wechseln (uebergang in app.c) */
            SDL_Surface *ueb_s = SDL_GetWindowSurface(fenster);
            int schl = az_seite_schluessel();
#ifdef GPU   /* 2.0: das sichtbare Bild bleibt auf dem Grafikchip - kein Speicher für die Kopie nötig */
            bool ueb_an = az_schl_vorher >= 0 && schl >= 0; (void)ueb_s;
#else
            bool ueb_an = ueb_bereit(ueb_s) && az_schl_vorher >= 0 && schl >= 0;
#endif
#ifdef VORSCHAU
            if (!getenv("VORSCHAU_UEBERGANG")) ueb_an = false;   /* Bildvergleiche der Tests bleiben unverändert */
#endif
#ifdef GPU
            if (ueb_an && schl != az_schl_vorher) gz_alt_merken();
#else
            if (ueb_an) memcpy(ueb_alt, ueb_s->pixels, ueb_groesse);
#endif
            az_zeichnen();
            uint64_t zd = mess_ms() - za;   /* nur das Zeichnen (ohne Überblenden) */
            if (schl >= 0 && az_schl_vorher >= 0 && schl != az_schl_vorher) az_wechsel_n++;
            if (ueb_an && schl != az_schl_vorher) uebergang(ueb_s, 0);
            if (schl >= 0) az_schl_vorher = schl;
            uint64_t ua = mess_ms();
            fenster_zeigen(); bild_zeit_az = jetzt;
            { uint64_t ud = mess_ms() - ua; az_aus_summe += ud; if (ud > az_aus_max) az_aus_max = ud; }   /* NEU 1.4: Ausgabe mitmessen */
            az_bild_messen(zd);
#ifdef NUR_LESEN
            {   /* NEU 1.3 (da_Chris86 19.11.2026: App kommt erst nach etwa 10 s): nur Testfassungen - Start der TV-App bis zum ersten Bild mit Daten */
                static bool gemeldet;
                if (!gemeldet && AZ) { gemeldet = true; char t[200]; snprintf(t, sizeof t, "Test-Zeiten TV-App: erstes Bild mit Daten %llu ms nach dem Start", (unsigned long long)(mess_ms() - mess_start)); plattform_melden(t); }
            }
#endif
            uint64_t ze = mess_ms(), st = __atomic_exchange_n(&az_zm_stand, 0, __ATOMIC_ACQ_REL), ta = st ? __atomic_exchange_n(&az_zm_taste, 0, __ATOMIC_ACQ_REL) : 0;
            if (ta) { az_tb_n++; az_tb_summe += ze - ta; if (ze - ta > az_tb_max) az_tb_max = ze - ta; }
            if (st || ze - za >= 30) ZM("ZEIT tv: Bild zeichnen %llu ms, Stand bis Bild %llu ms, Taste bis Bild %llu ms\n", (unsigned long long)(ze - za),
                                        (unsigned long long)(st ? ze - st : 0), (unsigned long long)(ta ? ze - ta : 0));
        }
        else SDL_Delay(8);
    }
    az_laeuft = false;
    for (int w = 0; w < 50; w++) { pthread_mutex_lock(&az_sende_m); int n = az_sende_n; pthread_mutex_unlock(&az_sende_m); if (!n) break; SDL_Delay(10); }   /* NEU 1.4: offene Befehle noch hinaus */
    az_befehl_sofort("{\"b\":\"tv\",\"weg\":true}");   /* der Hintergrund gibt Bilder/Videos ab jetzt nicht mehr ab */
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyWindow(fenster);
    SDL_Quit();
    return 0;
}
