/* PS5 Cleanup - TV-App im Hintergrundbetrieb
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *
 * anzeige.h - NEU 1.3 (Hintergrundbetrieb, Ziel da_Chris86 18.11.2026 21:37; Plan doku/PLAN_HINTERGRUND_1.3.md): Fassung ANZEIGE.
 * Die TV-App hat keinen Kern. Nachgeschaut und gelöscht wird nur im Hintergrund. Die App holt dieselben Daten wie die Browser-Seite
 * (/zustand mit "tv", /liste) von 127.0.0.1:9100 und zeichnet daraus die Seiten mit denselben Zeichenfunktionen wie bisher (*11). Ihre
 * Tasten schickt sie als Befehl "pad" (gedrückt, gehalten, losgelassen). Kein Bild wird übertragen (Ziel 5: kein Streaming).
 * Wird von app.c eingebunden (Fassung ANZEIGE); alles static.
 */
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
int close(int);   /* unistd.h nicht: app.c hat eine eigene Funktion dup() */
#include <errno.h>

/* ------------------------------------------------------------------ Verbindung zum Hintergrund (HTTP wie der Browser) */
static char az_host[64] = "127.0.0.1"; static int az_port = 9100;
static char az_schl[17];
/* eine Anfrage, ganze Antwort lesen (Connection: close). Gibt den Status zurück (0 = keine Verbindung); *body: malloc, mit 0 am Ende */
static int az_http(const char *methode, const char *pfad, const char *daten, char **body, size_t *n, int ms)
{
    *body = NULL; if (n) *n = 0;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return 0;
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
    if (kl <= 0 || (size_t)kl >= sizeof kopf || send(s, kopf, (size_t)kl, 0) != kl || (dl && send(s, daten, dl, 0) != (ssize_t)dl)) { close(s); return 0; }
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
#ifdef PS5_APP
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
        if (ok) return true;
        snprintf(az_ss_info, sizeof az_ss_info, "%s: keine ps5cleanup*.elf", AZ_APP_ORT);
    } else snprintf(az_ss_info, sizeof az_ss_info, "%s nicht lesbar (%d)", AZ_APP_ORT, errno);
    /* ohne Ordnerliste: die Namen, unter denen sie liegt */
    static const char *const N[] = { AZ_APP_ORT "/ps5cleanup.elf", AZ_APP_ORT "/ps5cleanup_v" VERSION_NUMMER ".elf" };   /* fester Name in der App (app_zip.py, Update, app_elf_nachlegen) */
    for (size_t i = 0; i < sizeof N / sizeof N[0]; i++) {
        struct stat s;
        if (stat(N[i], &s) == 0 && S_ISREG(s.st_mode) && s.st_size > 64 && (unsigned long long)s.st_size <= AZ_ELF_MAX) { snprintf(p, pn, "%s", N[i]); return true; }
    }
    return false;
}
static int az_elf_schicken(void)
{
    /* NEU 1.8 (PS5-Test .102 13.12.2026 13:14): als Oberfläche der ELF (Startordner PSCL00002) liegt keine ELF im App-Ordner - nach
     * "Beenden" öffnete die Kachel nur "PS5 Cleanup nicht gestartet". Die ELF wartet aber weiter auf 127.0.0.1:9099 (wie bis 1.7 der Druck
     * auf ihre Kachel): dort anklopfen - sie startet den Hintergrund und holt die Oberfläche nach vorn (start/ps5cleanup.c). */
    if (!strcmp(kennz11(), "ELF")) {
        int s = socket(AF_INET, SOCK_STREAM, 0);
        if (s < 0) { snprintf(az_ss_info, sizeof az_ss_info, "kein Netz (%d)", errno); return AZ_SS_FEHLER; }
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
        snprintf(az_ss_info, sizeof az_ss_info, "ELF 9099: %s", ok ? "ok" : "nicht gesendet");
        return ok ? AZ_SS_GESCHICKT : AZ_SS_FEHLER;
    }
    /* PS5-Test 25.11.2026: die App bekommt nur wenig Speicher am Stück (16 MB ließen sich nicht anfordern) - deshalb nicht die ganze
     * Datei laden, sondern in Stücken lesen und gleich weiterschicken */
    char p[300];
    if (!az_eigene_elf(p, sizeof p)) return AZ_SS_KEINE_ELF;
    int fd = open(p, O_RDONLY);
    if (fd < 0) { snprintf(az_ss_info, sizeof az_ss_info, "ELF nicht lesbar (%d)", errno); return AZ_SS_KEINE_ELF; }
    struct stat st; size_t n = fstat(fd, &st) == 0 ? (size_t)st.st_size : 0;
    enum { STUECK = 256 * 1024 };
    unsigned char *b = malloc(STUECK);
    if (!b) { close(fd); snprintf(az_ss_info, sizeof az_ss_info, "kein Speicher"); return AZ_SS_FEHLER; }
    ssize_t k0 = read(fd, b, STUECK);
    if (k0 < 64 || memcmp(b, "\x7f" "ELF", 4) || n < 64 || n > AZ_ELF_MAX) {   /* nur eine echte ELF wird geschickt */
        snprintf(az_ss_info, sizeof az_ss_info, "%zu Byte, keine ELF", n); free(b); close(fd); return AZ_SS_KEINE_ELF;
    }
    {   /* Codex-Prüfung 538: nur PS5 Cleanup selbst - die Datei muss unsere Kennung tragen (wie "Update holen", app/upd_suche.c) */
        size_t kl = strlen(KERN_KENNUNG), rest = 0; bool gefunden = false; ssize_t k = k0;
        unsigned char *c = malloc(STUECK + kl);
        if (!c) { free(b); close(fd); snprintf(az_ss_info, sizeof az_ss_info, "kein Speicher"); return AZ_SS_FEHLER; }
        while (!gefunden && k > 0) {
            memcpy(c + rest, b, (size_t)k); size_t m = rest + (size_t)k;
            for (size_t i = 0; !gefunden && i + kl <= m; i++) if (c[i] == (unsigned char)KERN_KENNUNG[0] && !memcmp(c + i, KERN_KENNUNG, kl)) gefunden = true;
            rest = m < kl - 1 ? m : kl - 1; memmove(c, c + m - rest, rest);   /* das Ende behalten - die Kennung kann über eine Stückgrenze gehen */
            if (!gefunden) k = read(fd, b, STUECK);
        }
        free(c);
        if (!gefunden || lseek(fd, 0, SEEK_SET) != 0 || (k0 = read(fd, b, STUECK)) < 64) {
            snprintf(az_ss_info, sizeof az_ss_info, "ELF ohne Kennung von PS5 Cleanup"); free(b); close(fd); return AZ_SS_KEINE_ELF;
        }
    }
    {   /* NEU 1.5 (Codex-Prüfung 589, Arbeitsplan Punkt 7): nie eine ÄLTERE ELF zu dieser App schicken - sonst liefe die neue App mit einem
         * alten Hintergrund (z. B. wenn die neue Version nur über den ELF-Loader kam und keine Datei auf der PS5 liegt). Dann der Hinweis,
         * die neue .elf einmal zu starten - sie legt sich selbst in die App. */
        enum { UEB = 48 }; char v[32] = ""; size_t rest = 0; ssize_t k = k0;
        unsigned char *c = malloc(STUECK + UEB);
        if (!c) { free(b); close(fd); snprintf(az_ss_info, sizeof az_ss_info, "kein Speicher"); return AZ_SS_FEHLER; }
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
        if (lseek(fd, 0, SEEK_SET) != 0 || (k0 = read(fd, b, STUECK)) < 64) { snprintf(az_ss_info, sizeof az_ss_info, "ELF nicht lesbar"); free(b); close(fd); return AZ_SS_KEINE_ELF; }
    }
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { snprintf(az_ss_info, sizeof az_ss_info, "kein Netz (%d)", errno); free(b); close(fd); return AZ_SS_KEIN_LADER; }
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
    snprintf(az_ss_info, sizeof az_ss_info, "%zu von %zu Byte an 9021", w, n);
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
            else if (az_schluessel_st > 0) snprintf(az_ss_info, sizeof az_ss_info, "Port 9100 von einem anderen Programm belegt");
        }
#endif
        /* Codex-Prüfung 539/540: eine Antwort ohne unseren Schlüssel (fremder Dienst) zählt nicht als "war schon verbunden" */
        if (!az_schl[0] && !az_schluessel_suchen()) { az_lauscht(az_schluessel_st > 0 ? -1 : az_schluessel_st); pthread_mutex_lock(&az_m); az_verbunden = false; pthread_mutex_unlock(&az_m); neu_zeichnen(); SDL_Delay(500); continue; }
        char p[96], *b = NULL; snprintf(p, sizeof p, "/zustand?v=%lu&k=%s", az_v, az_schl);
        int st = az_http("GET", p, NULL, &b, NULL, 10000);
        az_lauscht(st);
        if (st == 403) { az_schl[0] = 0; free(b); continue; }                 /* neuer Schlüssel (Hintergrund neu gestartet) */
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
        free(az_roh_zustand); az_roh_zustand = b; az_verbunden = true; az_verlust_seit = 0; az_stand_nr++;
        if (lb) { free(az_roh_liste); az_roh_liste = lb; }
        pthread_mutex_unlock(&az_m);
        neu_zeichnen();
    }
    return NULL;
}
static void az_befehl_sofort(const char *json)   /* wie der Browser: POST /befehl - wartet auf die Antwort */
{
    if (!az_schl[0]) return;
    char p[64], *b = NULL; snprintf(p, sizeof p, "/befehl?k=%s", az_schl);
    az_http("POST", p, json, &b, NULL, 3000);
    free(b);
}
/* NEU 1.4 (da_Chris86 23.11.2026: "dauert eine halbe Sekunde, bis er umschwenkt"): jeder Tastendruck wurde bisher in der Hauptschleife
 * abgeschickt und auf die Antwort gewartet - so lange stand das Zeichnen. Jetzt schickt ein eigener Faden die Befehle der Reihe nach ab;
 * die Hauptschleife reiht sie nur ein. */
#define AZ_SENDE_MAX 128
static char *az_sende[AZ_SENDE_MAX]; static int az_sende_a, az_sende_n; static bool az_sende_an;
static bool az_sende_laufend; static unsigned az_gesendet;   /* NEU 1.8: für die PC-Vorschau - Befehl unterwegs / Zahl der Befehle */
static pthread_mutex_t az_sende_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t az_sende_c = PTHREAD_COND_INITIALIZER;
static void *az_sende_faden(void *x)
{
    (void)x;
    for (;;) {
        pthread_mutex_lock(&az_sende_m);
        while (!az_sende_n) pthread_cond_wait(&az_sende_c, &az_sende_m);
        char *j = az_sende[az_sende_a]; az_sende_a = (az_sende_a + 1) % AZ_SENDE_MAX; az_sende_n--; az_sende_laufend = true;
        pthread_mutex_unlock(&az_sende_m);
        az_befehl_sofort(j); free(j);
        pthread_mutex_lock(&az_sende_m); az_sende_laufend = false; pthread_mutex_unlock(&az_sende_m);
    }
    return NULL;
}
static void az_befehl(const char *json)
{
    if (!az_schl[0] || !json) return;
    az_gesendet++;
    char *k = strdup(json);
    pthread_mutex_lock(&az_sende_m);
    if (!az_sende_an) { pthread_t t; if (pthread_create(&t, NULL, az_sende_faden, NULL) == 0) { pthread_detach(t); az_sende_an = true; } }
    bool rein = k && az_sende_an && az_sende_n < AZ_SENDE_MAX;
    if (rein) { az_sende[(az_sende_a + az_sende_n) % AZ_SENDE_MAX] = k; az_sende_n++; pthread_cond_signal(&az_sende_c); }
    pthread_mutex_unlock(&az_sende_m);
    if (!rein) { free(k); az_befehl_sofort(json); }   /* kein Faden oder Schlange voll: wie bisher direkt */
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
    pthread_mutex_unlock(&az_m);
    bool neu = false;
    /* NEU 1.4 (23.11.2026, Messung am PC: die App zeichnete auch ohne Änderung rund 90 Bilder pro Sekunde): kommt genau derselbe Stand
     * noch einmal, wird nicht neu gezeichnet - das spart auf der PS5 die meiste Rechenzeit */
    static char *z_alt, *l_alt;
    if (z && z_alt && !strcmp(z, z_alt)) { free(z); z = NULL; }
    if (l && l_alt && !strcmp(l, l_alt)) { free(l); l = NULL; }
    if (z) { cJSON *j = cJSON_Parse(z); if (j) { cJSON_Delete(AZ); AZ = j; neu = true; free(z_alt); z_alt = z; } else free(z); }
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
    text(tx, y + 38, 0, 22, S_TEXT2, kuerzen_still(0, 22, satz, x + w - 18 - tx));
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
    text_mitte((int)cx, (int)cy + 62, 0, 24, S_GRAU, az_s(s, "rest"));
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
            text(x, by + 4, 3, 40, S_TEXT_W, t2); x += textbreite(3, 40, t2); text(x, by, 3, 28, S_TEXT_W, t3);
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
        text(zx, ty + 30, 0, 24, S_GRAU, kuerzen(0, 24, az_s(x, "zusatz"), zb));
    }
    text_rechts(BREITE - R11_X - 32, ty + 36, 3, 52, S_TEXT_W, gross);
    if (az_b(x, "zaehlt")) text_rechts(BREITE - R11_X - 32 - textbreite(3, 52, gross) - 16, ty + 36, 0, 24, S_GRAU, T("wird noch gezählt …", "still counting …"));
    int ky = ty + 60 + 16, kh = y + h - 24 - ky, gap = 16, kw = (BREITE - 2 * R11_X - 64 - 6 * gap) / 7, ki = 0;
    const cJSON *z;
    cJSON_ArrayForEach(z, az_o(x, "k")) { bereichskachel11(tx + ki * (kw + gap), ky, kw, kh, az_n(z, "k", 0), az_s(z, "g"), az_s(z, "z")); ki++; }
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
        weg11(R11_X + ww + 24, wy, ww, wh, false, KN_DREIECK, T("Alles bereinigen", "Clean up everything"), T("Alles auf einmal – wie frisch eingerichtet, ohne Reset. Geschütztes bleibt.", "Everything at once – like freshly set up, without a reset. Protected data stays."));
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
        text(nx, ry + 72, 0, 24, gesp ? S_TEXT2 : S_GRAU, kuerzen(0, 24, unter, rechts - nx));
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
    if (zb) text(nx + nb + 14, cy + 10, 0, 24, gesp ? S_TEXT2 : S_GRAU, kuerzen(0, 24, zu, rechts - nx - nb - 14));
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
    kasten_zeichnen(x, y, w, h, az_b(ka, "mitbild") ? az_bild_e(az_s(ka, "i")) : NULL, k, az_s(ka, "t"), az_s(ka, "u"), ab, n,
                    az_wer(k, 900000 + az_n(tv, "mb", 0) * 1000 + az_n(tv, "mt", -1) + 1));
}
static void az_schirm_liste(const cJSON *tv)
{
    hintergrund11();
    const cJSON *si = az_o(tv, "sicht"); int sn = cJSON_GetArraySize(si);
    int az_lf_gilt = az_lf_an && az_lf_fg == az_n(AZ_LISTE, "fg", -1) && az_lf_lv == az_n(AZ_LISTE, "lv", -1);   /* NEU 1.4: lokale Markierung gilt nur fuer genau diese Listen-Fassung (fg Nachschau-Nr, lv Listenversion) */
    int ber = az_lf_gilt ? az_lf_fb : az_n(tv, "ber", 0);
    int k = ber >= 0 && ber < sn ? (int)cJSON_GetArrayItem(si, ber)->valuedouble : 1;
    const cJSON *bd = az_bereich(k), *bls = az_o(bd, "bl"); int nb = cJSON_GetArraySize(bls);
#if defined(ANZEIGE) && defined(PS5_APP)
    for (int wi = 0; wi < nb; wi++) {   /* NEU 1.4: Bilder des Reiters vorab holen - beim Scrollen nichts nachzuladen */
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
            const char *ti = kuerzen(1, 30, T("Was soll weg?", "What should go?"), xr - x - 24 - pb > 160 ? xr - x - 24 - pb : 160);
            text(x, gl11(cy - 22, 44, 30), 1, 30, S_TEXT, ti); x += textbreite(1, 30, ti) + 24;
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
        schritte11_passend(x, ox - 12, cy, 2);   /* 1.4: wie die App (1.3: sonst in Kurzform) */
    }
    int ty = R11_O + 50 + 20, th = 46;
    {   /* Reiter */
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
    int y0 = ty + th + 20, ph = FUSS11_Y - 20 - y0, kw = 520, kx = BREITE - R11_X - kw, lx = R11_X, lw = kx - 24 - lx;
    karte11(lx, y0, lw, ph, 20);
    int ox = lx + 16, ow = lw - 16 - 30, oy = y0 + 56, oh = y0 + ph - 8 - oy;
    {
        int n = 0; const cJSON *e; cJSON_ArrayForEach(e, az_o(AZ_LISTE, "e")) if (az_n(e, "k", -1) == k) n++;
        const char *rf = k == 7 ? T("was der Jailbreak zum Starten braucht", "what the jailbreak needs to start") : az_ist(az_s(tv, "sort"), "az") ? "A–Z" : T("größte zuerst", "largest first");
        const cJSON *bgs = az_bereich(k); const char *gs = bgs ? az_s(bgs, "gs") : "";   /* NEU 1.9: Summe des Reiters */
        if (!gs) gs = "";
        const char *zt = VERB(fa, a_fmt(fa, "%d", n), EINTRAEGE(n), gs[0] ? " · " : "", gs, " · ", rf);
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
        if (z[i].t == -1) az_kopf_zeile(ox, ow, ry, b, k, i == fz);
        else az_teil_zeile(ox, ow, ry, cJSON_GetArrayItem(az_o(b, "t"), z[i].t), k, i == fz);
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
            { -1, "L1R1", T("Bereich", "Area") }, { -1, "L2R2", T("Seite", "Page") }, { KN_O, NULL, T("Zurück", "Back") } , { KN_TOUCH, NULL, T("Backup", "Backup") } };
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
    /* Christian 16.12.2026: jede Spalte stapelt für sich - vorher standen die Punkte paarweise in Zeilen, ein zweizeiliger Punkt rechts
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
                  passt ? T("jetzt mit ✕ – löscht alles hier Gezeigte", "now with ✕ – deletes everything shown here") : VERB(fa, T("erst ", "type "), wort, T(" eintippen", " first")), 0.f);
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
                text(tx, ry2 + 26, 1, 28, S_TEXT_W, kuerzen(1, 28, nm, tb));
                text(tx, ry2 + 56, 0, 24, az_b(e, "rot") ? 0xFFB4AE : S_GRAU, kuerzen(0, 24, u, tb));
                text_rechts(lx + lw - 32 - 24, ry2 + zh / 2 + 10, 1, 26, S_TEXT_W, gr);
                ry2 += zh + zg;
            }
            if (z < gn[i]) text(lx + 32 + 24, ry2 + 22 - (z ? zg : 0), 0, 24, S_GRAU, a_fmt(fa, T("und %d weitere", "and %d more"), gn[i] - z));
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
    rw_sicht v; memset(&v, 0, sizeof v); rw_zeile z[RW_SICHT]; memset(z, 0, sizeof z); int i = 0;
    v.tab = az_n(o, "tab", 0); v.status = az_s(o, "st"); if (v.status && !v.status[0]) v.status = NULL; v.status_gold = az_b(o, "sg");
    v.laden = az_b(o, "laden"); v.lade_t = az_s(o, "lt"); v.lade_p = az_n(o, "lp", -1); v.leer_t = az_s(o, "leer");
    cJSON_ArrayForEach(e, az_o(o, "ber")) { if (i >= RW_BER) break; v.ber[i] = az_s(e, "n"); v.ber_an[i] = az_n(e, "an", 0); v.ber_k[i] = az_n(e, "k", 5); v.ber_n[i] = az_n(e, "z", 0); i++; }
    v.info = az_s(o, "inf"); v.blk_n = az_n(o, "bn", 0); v.blk_a = az_n(o, "ba", 0); v.blk_b = az_n(o, "bb", 0); v.teile = az_n(o, "tl", 0);   /* 20.12.2026 */
    {   const cJSON *k = az_o(o, "ka"), *a;
        if (k) {
            v.k_titel = az_s(k, "t"); v.k_unter = az_s(k, "u"); v.k_bild = az_s(k, "i"); if (v.k_bild && !v.k_bild[0]) v.k_bild = NULL; v.k_kat = az_n(k, "kat", 5);
            v.k_art = az_n(k, "art", 0); v.k_st = az_s(k, "st"); if (v.k_st && !v.k_st[0]) v.k_st = NULL;
            cJSON_ArrayForEach(a, az_o(k, "ab")) { if (v.k_n >= RW_KASTEN) break; v.k_f[v.k_n] = az_s(a, "f"); v.k_t[v.k_n] = az_s(a, "t"); v.k_n++; }
        } }
    v.bn = i; v.bi = az_n(o, "bi", 0); v.f = az_n(o, "f", 0); v.top = az_n(o, "top", 0); v.ges = az_n(o, "ges", 0); v.an = az_n(o, "an", 0);
    v.knopf = az_s(o, "kn"); if (v.knopf && !v.knopf[0]) v.knopf = NULL;
    v.quadrat = az_s(o, "qt"); if (v.quadrat && !v.quadrat[0]) v.quadrat = NULL;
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
            int tw = textbreite(3, 28, ge), gx = xg + (bw - (42 + 16 + tw)) / 2; if (gx < xg + 20) gx = xg + 20;
            knopf11(KN_X, gx, byy + bh / 2, S_TEXT_W); text(gx + 42 + 16, gl11(byy, bh, 28), 3, 28, S_TEXT_W, kuerzen_still(3, 28, ge, bw - 42 - 56));
        }
    }
    fussknopf kn[5]; int nk = 0;
    if (einzeln) kn[nk++] = (fussknopf){ KN_X, "OK", false };   /* 1.9 */
    else {
        kn[nk++] = (fussknopf){ KN_LINKSRECHTS, T("Knopf wählen", "Choose button"), false };
        kn[nk++] = (fussknopf){ KN_X, T("drücken", "Press"), false };
        kn[nk++] = (fussknopf){ KN_O, si[0] ? kuerzen_still(1, 22, si, 360) : T("Abbrechen", "Cancel"), false };   /* 1.4: statt "sicherer Knopf" der Name des Knopfs */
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
            int dy = (name_zwei_zeilen(cx, cy + 190 + 32 + 40, jetzt, lw - 80) - 1) * 40;   /* NEU 1.6: wie schirm_loeschen */
            const char *sw = az_s(x, "w");   /* NEU 1.4: wartet auf Sony (fern_tv.h) */
            long sek = az_n(le, "s", -1);
            text_mitte(cx, cy + 190 + 32 + 40 + 40 + dy, 0, 26, sw[0] ? S_GOLD_T : S_GRAU, kuerzen_still(0, 26, sw[0] ? sw : lz_hinweis(sim, sek), lw - 80));
            const char *h2 = sw[0] ? NULL : lz_hinweis2(sek, az_n(le, "d", 0));
            if (h2) text_mitte(cx, cy + 190 + 32 + 40 + 76 + dy, 0, 24, S_GRAU2, kuerzen_still(0, 24, h2, lw - 80));
        }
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
        if (!wartet) lz_name_teilen(&nm, &u, tb);   /* NEU 1.7: Art in die zweite Zeile (wie die App) */
        if (laeuft) {   /* NEU 1.6: läuft durch statt abgeschnitten - die Kennung bleibt, solange es derselbe Eintrag ist */
            static char az_lauf_name[200]; static uintptr_t az_lauf_id = 1;
            if (strcmp(az_lauf_name, nm)) { utf8_kopie(az_lauf_name, sizeof az_lauf_name, nm); az_lauf_id++; }
            laufschrift_still(tx, cy - (u[0] ? 4 : -10), 1, 28, S_TEXT_W, nm, tb, (const void *)az_lauf_id);
        }
        else if (wartet) text(tx, cy - (u[0] ? 4 : -10), 1, 28, S_TEXT2, kuerzen_still(1, 28, nm, tb));
        else text_passend(tx, cy - (u[0] ? 4 : -10), 1, 28, 22, S_TEXT_W, nm, tb);   /* NEU 1.7: erst kleiner, dann kürzen */
        if (u[0]) text(tx, cy + 28, 0, 24, S_GRAU, kuerzen_still(0, 24, u, tb));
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
        const char *nm = az_s(e, "n"), *wt = strstr(nm, " – ");
        const char *n1 = wt ? a_kopie_n(fa, nm, (size_t)(wt - nm)) : nm, *n2 = wt ? wt + strlen(" – ") : "";
        bild_kachel11(lx + 32 + 16, cy - 24, 48, 11, az_bild_e(az_s(e, "i")), az_n(e, "k", 0), n1, 1.f);   /* NEU 1.4: das Bild wie in der ELF (vorher nur Buchstaben) */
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
            text(tx, cy - (unter[0] ? 4 : -10), 1, 28, S_TEXT_W, kuerzen_still(1, 28, n1, tb));
            if (unter[0]) text(tx, cy + 28, 0, 24, S_GRAU, kuerzen_still(0, 24, unter, tb));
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
        if (aktion) {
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
        text_passend(x + 32 + 24 + 46, iy + 136, 0, 24, 20, S_TEXT2, VERB(fa, T("△ Update holen – kommt dorthin, wo PS5 Cleanup liegt: ", "△ Get update – goes where PS5 Cleanup is: "), az_s(o, "ortn")), w - 64 - 48 - 46);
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
    az_mb_n = az_mb_17 = az_mb_33 = 0; az_mb_summe = az_mb_max = 0; az_aus_summe = az_aus_max = 0; az_mb_seit = t;
}
static void az_zeichnen(void)   /* NEU 1.4: die kurze Meldung zuletzt, über der Optionen-Tafel */
{
    kurz11_offen = false; az_zeichnen_innen(); kurz11_nachholen();
}
static void az_zeichnen_innen(void)
{
    if (fa) arena_frei(fa);
    fa = arena_neu();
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
    return true;
}
static bool az_lf_bereich(void)   /* △: alle an/aus im Bereich */
{
    az_lf_sync(); int nb = 0, k = 1; az_lf_bls(&nb, &k);
    az_befehl(a_fmt(fa, "{\"b\":\"bereich\",\"fg\":%d,\"k\":%d}", az_n(AZ_LISTE, "fg", -1), k)); return true;
}
static bool az_lf_seite(void) { const cJSON *tv = az_o(AZ, "tv"); return az_ist(az_s(tv, "s"), "liste") && !az_b(tv, "opt") && !az_b(tv, "prot") && !az_o(tv, "fi")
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
static void az_speicher_text(char *z, size_t n)
{
    snprintf(z, n, "Arena %zu KB (Spitze %zu KB), mmap %zu KB, Kachelbilder %d", basis_speicher_belegt() / 1024, basis_speicher_spitze() / 1024,
             __atomic_load_n(&gross_mmap_bytes, __ATOMIC_RELAXED) / 1024, kb_anzahl());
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
        if (!strcmp(z, "ENDE")) { laeuft = false; return; }
    }
}
#endif
/* ------------------------------------------------------------------ Hauptschleife der TV-App */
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
        Uint32 jetzt = SDL_GetTicks();
        /* NEU 1.4 (PS5-Messung 23.11.2026: ein Bild der App braucht jetzt meist 9-15 ms + 3 ms Ausgabe): Bewegung mit bis zu 60 Bildern/s
         * statt 30 (Halten, Laufschrift) bzw. 16 (Arbeits-Seiten) - die Bewegung rechnet nach der Zeit, sie wird nur feiner, nicht schneller */
        if ((kreis_seit || az_x_seit) && jetzt - bild_zeit_az >= 16) neu_zeichnen();
        if (leucht_bis && (Sint32)(jetzt - leucht_bis) >= 0) { leucht_bis = 0; neu_zeichnen(); }
        if (lauf_aktiv && (Sint32)(jetzt - lauf_naechst) >= 0 && jetzt - bild_zeit_az >= 16) neu_zeichnen();   /* Laufschrift, Ringe (wie programm()) */
        if (G.beschaeftigt && jetzt - bild_zeit_az >= 33) neu_zeichnen();                                     /* Arbeits-Seiten: Balken, Zeit */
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
            bool ueb_an = ueb_bereit(ueb_s) && az_schl_vorher >= 0 && schl >= 0;
#ifdef VORSCHAU
            if (!getenv("VORSCHAU_UEBERGANG")) ueb_an = false;   /* Bildvergleiche der Tests bleiben unverändert */
#endif
            if (ueb_an) memcpy(ueb_alt, ueb_s->pixels, ueb_groesse);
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
