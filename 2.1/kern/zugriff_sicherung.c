/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * zugriff_sicherung.c - NEU 1.9 (16.12.2026, doku/ENTWURF_SICHERN_WIEDERHERSTELLEN_1.9.md, Bauplan Schritt B): die Dateibefehle von
 * Sichern und Wiederherstellen (zugriff.h BEF_STAT_FRAGE, BEF_SICHERN_DATEI, BEF_ZURUECK_ORDNER, BEF_ZURUECK_DATEI). Direkt aufs
 * Dateisystem - auf der PS5 ohne Wurzel, am PC unter der Wurzel eines Testbaums (wie zugriff_datei.c).
 *
 * Sicherheitsregeln:
 *   - Geschrieben wird beim Sichern NUR in einen Ordner ".../PS5-Cleanup-Sicherung/..." auf einem USB-Laufwerk oder der M.2
 *     (zugriff_sicherung_ablage_ok), beim Zurückholen NUR in die Datenbereiche, die gesichert werden (zugriff_sicherung_zurueck_ok).
 *   - Kein Pfad mit "..", keine Verknüpfung auf dem Weg (lstat je Stufe) - eine Sicherung kommt von einem Laufwerk und könnte verändert sein.
 *   - Jede Datei wird erst daneben geschrieben (".ps5c"), zurückgelesen und mit der Prüfsumme verglichen; erst dann ersetzt sie (rename)
 *     das Ziel. Stimmt etwas nicht, bleibt das Ziel, wie es war.
 *   - Verändernde Aufrufe nur in Fassungen mit KERN_LOESCHEN (app/bauen.sh prüft das); ohne geht nur STAT?.
 */
#include "zugriff.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>   /* 1.9 (20.12.2026): clock_gettime für die Zeiten beim Zurückholen */
#include <sys/statvfs.h>
#include <dirent.h>
#include <pthread.h>
#include <signal.h>
#include <setjmp.h>
#if defined(__x86_64__)
#include <cpuid.h>
#include <immintrin.h>
#endif

static antwort A(arena *a, int code, const char *text) { antwort r = { code, a_kopie(a, text), 0 }; return r; }

/* ---- SHA-256 stückweise (kern_sha256 rechnet nur in einem Stück) ---- */
typedef struct { uint32_t h[8]; uint64_t n; unsigned char b[64]; size_t bl; } si_sha;
static const uint32_t K256[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
    0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
    0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
    0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static void sha_block(si_sha *c, const unsigned char *p)
{
    uint32_t w[64], s[8];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(s, c->h, sizeof s);
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = s[7] + (ROR(s[4], 6) ^ ROR(s[4], 11) ^ ROR(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K256[i] + w[i];
        uint32_t t2 = (ROR(s[0], 2) ^ ROR(s[0], 13) ^ ROR(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t1; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) c->h[i] += s[i];
}
/* NEU 1.9 (Konsolentest .102 19.12.2026, da_Chris86: "mindestens 200 MB/s"): die SHA-Befehle des Prozessors (AMD seit Zen 1, die PS5 hat
 * Zen 2) - am PC gemessen 1599 MB/s statt 280 MB/s mit dem C-Code, 300 Zufallsvergleiche gleich. Nur wenn der Prozessor sie meldet UND ein
 * Probelauf mit bekanntem Ergebnis stimmt (Schutz gegen "unerlaubter Befehl" - dann bleibt es beim C-Code). */
#if defined(__x86_64__)
__attribute__((target("sha,sse4.1,ssse3")))
static void sha_bloecke_ni(uint32_t h[8], const unsigned char *d, size_t nb)
{
    const __m128i MASKE = _mm_set_epi64x(0x0c0d0e0f08090a0bULL, 0x0405060700010203ULL);
    __m128i t = _mm_loadu_si128((const __m128i *)&h[0]), s1 = _mm_loadu_si128((const __m128i *)&h[4]);
    t = _mm_shuffle_epi32(t, 0xB1); s1 = _mm_shuffle_epi32(s1, 0x1B);
    __m128i s0 = _mm_alignr_epi8(t, s1, 8); s1 = _mm_blend_epi16(s1, t, 0xF0);
    while (nb--) {
        __m128i a0 = s0, a1 = s1, w[4];
        for (int i = 0; i < 16; i++) {
            if (i < 4) w[i] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(d + 16 * i)), MASKE);
            else {
                __m128i x = _mm_sha256msg1_epu32(w[i & 3], w[(i + 1) & 3]);
                x = _mm_add_epi32(x, _mm_alignr_epi8(w[(i + 3) & 3], w[(i + 2) & 3], 4));
                w[i & 3] = _mm_sha256msg2_epu32(x, w[(i + 3) & 3]);
            }
            __m128i m = _mm_add_epi32(w[i & 3], _mm_loadu_si128((const __m128i *)&K256[4 * i]));
            s1 = _mm_sha256rnds2_epu32(s1, s0, m);
            m = _mm_shuffle_epi32(m, 0x0E);
            s0 = _mm_sha256rnds2_epu32(s0, s1, m);
        }
        s0 = _mm_add_epi32(s0, a0); s1 = _mm_add_epi32(s1, a1);
        d += 64;
    }
    t = _mm_shuffle_epi32(s0, 0x1B); s1 = _mm_shuffle_epi32(s1, 0xB1);
    s0 = _mm_blend_epi16(t, s1, 0xF0); s1 = _mm_alignr_epi8(s1, t, 8);
    _mm_storeu_si128((__m128i *)&h[0], s0); _mm_storeu_si128((__m128i *)&h[4], s1);
}
static sigjmp_buf sha_probe_sp;
static void sha_probe_sig(int s) { (void)s; siglongjmp(sha_probe_sp, 1); }
static int SHA_NI = -1;   /* -1 ungeprüft, 0 nein, 1 ja */
static pthread_mutex_t sha_ni_m = PTHREAD_MUTEX_INITIALIZER;
static bool sha_ni_da(void)
{
    if (__atomic_load_n(&SHA_NI, __ATOMIC_ACQUIRE) >= 0) return SHA_NI > 0;
    pthread_mutex_lock(&sha_ni_m);
    if (SHA_NI < 0) {
        unsigned a, b, c, d; int ja = 0;
        if (__get_cpuid_count(7, 0, &a, &b, &c, &d) && (b & (1u << 29)) && __get_cpuid(1, &a, &b, &c, &d) && (c & (1u << 19)) && (c & (1u << 9))) {
            /* Probelauf: SHA-256 von "abc" (ein Block) - ein unerlaubter Befehl wird abgefangen statt das Programm zu beenden */
            static const uint32_t h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
            unsigned char blk[64] = { 'a', 'b', 'c', 0x80 }; blk[63] = 24;
            uint32_t h[8]; memcpy(h, h0, sizeof h);
            struct sigaction neu, alt_ill, alt_segv; memset(&neu, 0, sizeof neu); neu.sa_handler = sha_probe_sig; sigemptyset(&neu.sa_mask);
            sigaction(SIGILL, &neu, &alt_ill); sigaction(SIGSEGV, &neu, &alt_segv);
            if (sigsetjmp(sha_probe_sp, 1) == 0) { sha_bloecke_ni(h, blk, 1); ja = h[0] == 0xba7816bf && h[7] == 0xf20015ad; }
            sigaction(SIGILL, &alt_ill, NULL); sigaction(SIGSEGV, &alt_segv, NULL);
        }
        __atomic_store_n(&SHA_NI, ja, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&sha_ni_m);
    return SHA_NI > 0;
}
#else
static bool sha_ni_da(void) { return false; }
static void sha_bloecke_ni(uint32_t h[8], const unsigned char *d, size_t nb) { (void)h; (void)d; (void)nb; }
#endif
static void sha_an(si_sha *c)
{
    static const uint32_t h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(c->h, h0, sizeof h0); c->n = 0; c->bl = 0;
}
static void sha_dazu(si_sha *c, const unsigned char *d, size_t n)
{
    bool ni = sha_ni_da();
    c->n += n;
    while (n) {
        if (c->bl == 0 && n >= 64) {   /* 1.9: ganze Blöcke direkt aus dem Puffer (ohne Umkopieren) */
            size_t nb = n / 64;
            if (ni) sha_bloecke_ni(c->h, d, nb); else for (size_t i = 0; i < nb; i++) sha_block(c, d + 64 * i);
            d += nb * 64; n -= nb * 64; continue;
        }
        size_t m = 64 - c->bl; if (m > n) m = n;
        memcpy(c->b + c->bl, d, m); c->bl += m; d += m; n -= m;
        if (c->bl == 64) { if (ni) sha_bloecke_ni(c->h, c->b, 1); else sha_block(c, c->b); c->bl = 0; }
    }
}
static void sha_ende(si_sha *c, char hex[65])
{
    uint64_t bits = c->n * 8; unsigned char eins = 0x80, null = 0;
    sha_dazu(c, &eins, 1);
    while (c->bl != 56) sha_dazu(c, &null, 1);
    unsigned char l[8]; for (int i = 0; i < 8; i++) l[i] = (unsigned char)(bits >> (56 - 8 * i));
    sha_dazu(c, l, 8);
    for (int i = 0; i < 8; i++) snprintf(hex + 8 * i, 9, "%08x", c->h[i]);
}

/* ---- erlaubte Orte ---- */
static bool beginnt(const char *p, const char *q) { return strncmp(p, q, strlen(q)) == 0; }
static bool pfad_sauber(const char *p)
{
    if (!p || p[0] != '/' || strstr(p, "/../") || strstr(p, "/./") || strstr(p, "//")) return false;
    size_t l = strlen(p);
    if (l >= 3 && !strcmp(p + l - 3, "/..")) return false;
    if (l >= 2 && !strcmp(p + l - 2, "/.")) return false;
    return true;
}
/* Ablage der Sicherung: /mnt/usb<N>/PS5-Cleanup-Sicherung/... oder /mnt/ext<N>/PS5-Cleanup-Sicherung/... (USB-Laufwerk, M.2) */
bool zugriff_sicherung_ablage_ok(const char *p)
{
    if (!pfad_sauber(p)) return false;
    const char *r;
    if (beginnt(p, "/mnt/usb")) r = p + 8; else if (beginnt(p, "/mnt/ext")) r = p + 8; else return false;
    if (*r < '0' || *r > '9') return false;
    while (*r >= '0' && *r <= '9') r++;
    return beginnt(r, "/PS5-Cleanup-Sicherung/") && r[strlen("/PS5-Cleanup-Sicherung/")] != 0;
}
/* NEU 1.9 (21.12.2026): Merkliste fürs Programmlesen - genau /mnt/usb<N>/ps5cleanup_merkliste<endung> */
static bool merkliste_ok(const char *p, const char *endung)
{
    if (!p || !pfad_sauber(p) || !beginnt(p, "/mnt/usb")) return false;
    const char *r = p + 8;
    if (*r < '0' || *r > '9') return false;
    while (*r >= '0' && *r <= '9') r++;
    return beginnt(r, "/ps5cleanup_merkliste") && !strcmp(r + strlen("/ps5cleanup_merkliste"), endung);
}
/* zurück nur in die Datenbereiche, die gesichert werden (Spielstände, Trophäen, Aufnahmen, App-Daten, Homebrew-Apps, Datenordner) */
#define ALT_ENDE ".ps5c_alt"   /* aufgehobener Stand beim Ersetzen von PS4-Fortschritt (BEF_ZURUECK_ALT) */
bool zugriff_sicherung_zurueck_ok(const char *p)
{
    if (!pfad_sauber(p)) return false;
    static const char *const orte[] = {
        "/user/home/", "/user/download/", "/user/data/", "/data/", "/user/trophy/conf/", "/user/trophy2/nobackup/conf/",
        "/user/np_uds/nobackup/conf/", "/user/av_contents/", "/user/homebrew/", NULL };
    for (int i = 0; orte[i]; i++) if (beginnt(p, orte[i]) && p[strlen(orte[i])] != 0) return true;
    /* NEU 1.9 (da_Chris86 20.12.2026: fehlende Kacheln wirken wie ein misslungenes Zurückholen): Dateien einer Tool-Kachel in
     * /user/app/<Kennung>/ - nie Sonys App-Dateien (app.pkg, app.pbm, app.json, app.xml legt Sonys Installer selbst an) */
    if (beginnt(p, "/user/app/") && (strlen(p) == 19 || (strlen(p) > 20 && p[19] == '/'))) {   /* der Ordner selbst oder etwas darin */
        for (int i = 10; i < 14; i++) if (p[i] < 'A' || p[i] > 'Z') return false;
        for (int i = 14; i < 19; i++) if (p[i] < '0' || p[i] > '9') return false;
        return p[19] == 0 || strncmp(p + 20, "app.", 4) != 0;
    }
    return false;
}

antwort (*zugriff_sicherung_db)(arena *a, const char *art, const char *db, const char *schluessel, const char *sql) = NULL;
antwort (*zugriff_pkg_installieren)(arena *a, const char *pkg, const char *kennung) = NULL;
antwort (*zugriff_kachel_eintragen)(arena *a, const char *kennung) = NULL;
#ifdef KERN_LOESCHEN
/* Titel-Kennung wie CUSA12345 / PPSA12345 / ITEM00001: 4 Großbuchstaben, 5 Ziffern */
static bool kennung_ok(const char *k)
{
    if (!k || strlen(k) != 9) return false;
    for (int i = 0; i < 4; i++) if (k[i] < 'A' || k[i] > 'Z') return false;
    for (int i = 4; i < 9; i++) if (k[i] < '0' || k[i] > '9') return false;
    return true;
}
#endif

/* Sonys Listen: Spielstände je Konto (PS5/PS4) und die Aufnahmen-Liste - nichts sonst */
bool zugriff_sicherung_db_ok(const char *art, const char *db)
{
    if (!art || !db) return false;
    /* NEU 2.0: "aufnahme@<Kennung des Kontos>" beim Eintragen - Platz des Kontos in Sonys Liste (sdb_konto_platz) */
    if (!strcmp(art, "aufnahme") || (beginnt(art, "aufnahme@") && strlen(art + 9) == 8 && strspn(art + 9, "0123456789abcdef") == 8)) return !strcmp(db, "/system_data/priv/mms/av_content.db");
    if (strcmp(art, "spielstand") != 0) return false;
    const char *r;
    if (beginnt(db, "/system_data/savedata_prospero/")) r = db + 31; else if (beginnt(db, "/system_data/savedata/")) r = db + 22; else return false;
    for (int i = 0; i < 8; i++) if (!((r[i] >= '0' && r[i] <= '9') || (r[i] >= 'a' && r[i] <= 'f'))) return false;
    return !strcmp(r + 8, "/db/user/savedata.db");
}
/* n-tes Stück (ab 0) bzw. alles ab dem n-ten Stück (SQL darf den Trenner nicht enthalten - er kommt in Sonys Listen nicht vor) */
static const char *db_teil(arena *a, const char *s, int nr)
{
    for (int i = 0; i < nr; i++) { s = strchr(s, ZS_TRENNER); if (!s) return NULL; s++; }
    const char *e = strchr(s, ZS_TRENNER);
    return e ? a_kopie_n(a, s, (size_t)(e - s)) : a_kopie(a, s);
}
static const char *db_rest(const char *s, int nr)
{
    for (int i = 0; i < nr; i++) { s = strchr(s, ZS_TRENNER); if (!s) return NULL; s++; }
    return s;
}

/* kein Teil des Weges (unterhalb der Wurzel) eine Verknüpfung */
static bool ohne_verknuepfung(const char *wurzel, const char *v, bool letzter_auch)
{
    char b[1024];
    size_t wl = strlen(wurzel);
    if (wl + strlen(v) >= sizeof b) return false;
    memcpy(b, wurzel, wl);
    for (const char *q = v + 1; ; q++) {
        if (*q == '/' || *q == 0) {
            size_t l = (size_t)(q - v);
            memcpy(b + wl, v, l); b[wl + l] = 0;
            struct stat st;
            bool letzter = *q == 0;
            if (lstat(b, &st) == 0 && S_ISLNK(st.st_mode) && (!letzter || letzter_auch)) return false;
            if (letzter) return true;
        }
    }
}

static const char *echt(arena *a, const char *wurzel, const char *v) { return VERB(a, wurzel, v); }

#ifdef KERN_LOESCHEN   /* nur im schreibfaehigen Build - im Nur-Lese-UI sind mkdir/chown gesperrt */
/* NEU 1.9 (Konsolentest .102 19.12.2026: "/user/data/homebrew/<Kennung> 550 Ordner nicht anlegbar"): alle fehlenden Zwischenordner oberhalb
 * von z anlegen - nur innerhalb der erlaubten Rueckhol-Bereiche (zugriff_sicherung_zurueck_ok), nie einer Verknuepfung folgen. So klappt das
 * Zurueckholen auch auf einer Konsole, auf der der uebergeordnete Ordner (z. B. /user/data/homebrew) noch gar nicht existiert. */
/* Prüfung 704 P3-3: die eben angelegten (leeren) Zwischenordner von unten bis erst wieder entfernen - rmdir lässt Volles stehen */
static void eltern_weg(arena *a, const char *wurzel, const char *z, const char *erst)
{
    if (!erst) return;
    int e0 = errno;   /* die Fehlermeldung des Aufrufers bleibt */
    char *pf = a_kopie(a, z);
    size_t ne = strlen(erst);
    for (char *s = strrchr(pf, '/'); s && (size_t)(s - pf) >= ne; s = strrchr(pf, '/')) {
        *s = 0;
        rmdir(echt(a, wurzel, pf));
        if (strlen(pf) == ne) break;
    }
    errno = e0;
}
/* E-2912-02 (da_Chris86 29.12.2026 16:35: "wieso muss ich erst ein Spiel starten, wenn ja auf der Sicherung alles da ist?"): auf einer frisch
 * installierten PS5 fehlen die Ordner, die Sony erst beim ersten Spielstart anlegt. Fehlt einer davon, legt ihn PS5 Cleanup beim Zurückholen genau
 * so an: Rechte wie an der .44 (14.42, Dateiliste 24.12.2026: Trophäen und Statistik 0770, Spielstände 0700), Besitzer wie der Ordner darüber.
 * Nur diese Ordner, nur in einem vorhandenen Konto - ein Konto legt PS5 Cleanup nie an. Rückgabe: Rechte, 0 = nicht dabei. */
static unsigned sony_ordner_rechte(const char *p)
{
    static const struct { const char *p; unsigned m; } KONTO[] = {
        { "savedata_prospero", 0700 }, { "savedata", 0700 }, { "savedata_prospero_meta", 0700 }, { "savedata_prospero_meta/user", 0700 },
        { "savedata_meta", 0700 }, { "savedata_meta/user", 0700 },
        /* NEU 2.1 (F-115, Vergleich der drei echten Stände der .44 am 1.1.2027): Notizen zum Cloud-Abgleich - ohne diese Ordner kam kein PS5-Spielstand zurück */
        { "savedata_prospero_for_cloud", 0700 }, { "savedata_prospero_for_cloud/sync", 0700 }, { "savedata_prospero_for_cloud/auto_sync", 0770 },
        { "savedata_for_cloud", 0700 }, { "savedata_for_cloud/sync", 0700 }, { "savedata_for_cloud/auto_sync", 0770 },
        { "trophy", 0770 }, { "trophy/data", 0770 },
        { "trophy2", 0770 }, { "trophy2/nobackup", 0770 }, { "trophy2/nobackup/data", 0770 },
        { "np_uds", 0770 }, { "np_uds/nobackup", 0770 }, { "np_uds/nobackup/stats", 0770 }, { NULL, 0 } };
    static const char *const LISTEN[] = { "/user/trophy", "/user/trophy/conf", "/user/trophy2", "/user/trophy2/nobackup", "/user/trophy2/nobackup/conf",
                                          "/user/np_uds", "/user/np_uds/nobackup", "/user/np_uds/nobackup/conf", NULL };
    for (int i = 0; LISTEN[i]; i++) if (!strcmp(p, LISTEN[i])) return 0770;
    if (strncmp(p, "/user/home/", 11) != 0 || strspn(p + 11, "0123456789abcdef") != 8 || p[19] != '/') return 0;
    for (int i = 0; KONTO[i].p; i++) if (!strcmp(p + 20, KONTO[i].p)) return KONTO[i].m;
    return 0;
}
static bool sony_ordner_anlegen(const char *r, unsigned m, bool besitzer)
{
    char ob[1100]; struct stat st;
    if (strlen(r) >= sizeof ob) { errno = ENAMETOOLONG; return false; }
    snprintf(ob, sizeof ob, "%s", r); char *s = strrchr(ob, '/'); if (!s || s == ob) { errno = EINVAL; return false; }
    *s = 0;
    if (lstat(ob, &st) != 0) return false;   /* der Ordner darüber fehlt (z. B. das Konto) */
    if (!S_ISDIR(st.st_mode)) { errno = ENOTDIR; return false; }
    if (mkdir(r, (mode_t)m) != 0) return false;
    if ((besitzer && chown(r, st.st_uid, st.st_gid) != 0) || chmod(r, (mode_t)m) != 0) { int e2 = errno; rmdir(r); errno = e2; return false; }
    return true;
}
static bool zurueck_eltern_anlegen(arena *a, const char *wurzel, const char *z, unsigned u, unsigned g, bool besitzer, const char **erst)
{
    *erst = NULL;
    /* Prüfung 703 P2-3: unter /user/data alles; Sonys Ordner für Spielstände und Trophäen nur die aus sony_ordner_rechte (E-2912-02), Konten nie.
     * 1.9 (Konsolentest .102 20.12.2026): Aufnahmen doch - Sonys Löschdienst räumt den leeren Sammelordner (/user/av_contents/photo/
     * NPXS40087) mit weg, ohne ihn kam keine Aufnahme mehr zurück ("550 Ordner nicht anlegbar"); von Hand angelegt zeigte die Galerie sie (15.12.) */
    size_t ab = strncmp(z, "/user/data/", 11) == 0 ? 11 : strncmp(z, "/user/av_contents/", 18) == 0 ? 18 : 0;
    const bool aufn = ab == 18;   /* F-145 (.44 02.01.2027, Vergleich vorher/nachher): Sonys Ordner der Aufnahmen haben 755, zurückgeholte hatten 777 */
    const bool sony = !ab && (!strncmp(z, "/user/home/", 11) || !strncmp(z, "/user/trophy/", 13) || !strncmp(z, "/user/trophy2/", 14) || !strncmp(z, "/user/np_uds/", 13));
    if (sony) ab = !strncmp(z, "/user/home/", 11) ? 11 : 6;
    if (!ab) return true;
    size_t n = strlen(z);
    char *pf = a_kopie(a, z);
    for (size_t i = ab; i < n; i++) {
        if (pf[i] != '/') continue;
        pf[i] = 0;
        bool ok = true;
        if (!ohne_verknuepfung(wurzel, pf, true)) { errno = ELOOP; ok = false; }
        else {
            const char *r = echt(a, wurzel, pf);
            struct stat st;
            unsigned sm = 0;
            if (lstat(r, &st) == 0) { if (!S_ISDIR(st.st_mode)) { errno = ENOTDIR; ok = false; } }
            else if (sony && errno != ENOENT) ok = false;
            else if (sony && (sm = sony_ordner_rechte(pf)) == 0) {   /* unbekannter Ordner in einem Konto: nur, was in der Sicherung selbst steht, legt ihn an */
                errno = ENOENT; ok = false; }
            else if (sony) { if (sony_ordner_anlegen(r, sm, besitzer)) { if (!*erst) *erst = a_kopie(a, pf); } else if (errno != EEXIST) ok = false; }
            else if (mkdir(r, aufn ? 0755 : 0777) != 0) { if (errno != EEXIST) ok = false; }
            else if (besitzer && chown(r, (uid_t)u, (gid_t)g) != 0) { int e2 = errno; rmdir(r); errno = e2; ok = false; }   /* Prüfung 703 P3-1: nie still */
            else if (!*erst) *erst = a_kopie(a, pf);
        }
        if (!ok) { int e2 = errno; eltern_weg(a, wurzel, a_kopie(a, pf), *erst); *erst = NULL; errno = e2; pf[i] = '/'; return false; }
        pf[i] = '/';
    }
    return true;
}
#endif

/* "200 <f|d> <größe> <modus oktal> <uid> <gid> <zeit>" */
static antwort stat_antwort(arena *a, const struct stat *st)
{
    return A(a, 200, a_fmt(a, "200 %c %lld %o %u %u %lld", S_ISDIR(st->st_mode) ? 'd' : 'f', (long long)st->st_size,
                           (unsigned)(st->st_mode & 07777), (unsigned)st->st_uid, (unsigned)st->st_gid, (long long)st->st_mtime));
}

/* Prüfsumme einer Datei (stückweise); -1 = nicht lesbar */
static long long datei_sha_fd(int fd, char hex[65]);
static long long datei_sha(const char *r, char hex[65])
{
    int fd = open(r, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return -1;
    return datei_sha_fd(fd, hex);
}
static long long datei_sha_fd(int fd, char hex[65])   /* schließt fd */
{
    si_sha c; sha_an(&c);
    unsigned char *puf = malloc(1 << 16);
    if (!puf) { close(fd); return -1; }
    long long n = 0; ssize_t m;
    while ((m = read(fd, puf, 1 << 16)) > 0) { sha_dazu(&c, puf, (size_t)m); n += m; }
    close(fd); free(puf);
    if (m < 0) return -1;
    sha_ende(&c, hex);
    return n;
}

_Thread_local int (*zugriff_sicherung_als_besitzer)(arena *a, const char *v, const char *r) = NULL;   /* NEU 1.9 (zugriff.h) */
_Thread_local bool (*zugriff_sicherung_weiter)(long long n) = NULL;   /* NEU 1.9 (zugriff.h): Fortschritt/Abbrechen mitten in einer Datei */
_Thread_local int (*zugriff_sicherung_stat_als_besitzer)(arena *a, const char *v, const char *r, struct stat *st) = NULL;   /* NEU 1.9 (zugriff.h) */
/* NEU 1.9 (da_Chris86 19.12.2026 20:16 "wieso speichert PS5 Cleanup bei den Backups nicht eine einzige Datei?"): ein Archiv (tar, am PC mit
 * 7-Zip lesbar) je Stand statt tausender Einzeldateien. Teile zu knapp 4 GB (FAT32-Grenze): X.tar.001, X.tar.002 …; während des Schreibens
 * heißen sie *.ps5c und werden erst am Ende umbenannt - ein Neustart hinterlässt nie ein halbes Archiv unter dem echten Namen. */
#define TEIL_MAX (4000LL << 20)
static const char *teil_name(char *b, size_t bn, const char *basis, int nr, bool tmp) { snprintf(b, bn, "%s.%03d%s", basis, nr, tmp ? ".ps5c" : ""); return b; }
/* F-055 (30.12.2026): in welchem Teil des Archivs basis (X.tar) liegen die groesse Byte ab versatz? false = sie gehen über zwei Teile */
bool kern_archiv_stelle(arena *a, const char *basis, long long versatz, long long groesse, const char **datei, long long *ab)
{
    if (versatz < 0 || groesse < 1 || versatz % TEIL_MAX + groesse > TEIL_MAX) return false;
    char b[860]; *datei = a_kopie(a, teil_name(b, sizeof b, basis, (int)(versatz / TEIL_MAX) + 1, false)); *ab = versatz % TEIL_MAX;
    return true;
}
#ifdef KERN_LOESCHEN
static const char *teil(arena *a, const char *s, int nr)   /* nr-tes Stück (ab 0) von "a\x1fb\x1fc"; NULL = fehlt */
{
    for (int i = 0; i < nr; i++) { s = strchr(s, ZS_TRENNER); if (!s) return NULL; s++; }
    const char *e = strchr(s, ZS_TRENNER);
    return e ? a_kopie_n(a, s, (size_t)(e - s)) : a_kopie(a, s);
}

/* NEU 1.9: Baum in der Sicherung löschen, ohne einer Verknüpfung zu folgen (die wird selbst gelöscht, nicht ihr Ziel) */
static void weg_baum(const char *r, int tiefe, int *fehler)
{
    struct stat st;
    if (lstat(r, &st) != 0) return;
    if (S_ISDIR(st.st_mode) && tiefe < 64) {
        DIR *d = opendir(r);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                size_t l = strlen(r) + strlen(e->d_name) + 2;
                char *k = malloc(l);
                if (!k) { (*fehler)++; continue; }
                snprintf(k, l, "%s/%s", r, e->d_name);
                weg_baum(k, tiefe + 1, fehler);
                free(k);
            }
            closedir(d);
        }
        if (rmdir(r) != 0) (*fehler)++;
    } else if (unlink(r) != 0) (*fehler)++;
}
/* Ordner der Ablage anlegen (nur unterhalb von .../PS5-Cleanup-Sicherung) */
static bool ablage_ordner(arena *a, const char *wurzel, const char *v)
{
    char *k = a_kopie(a, v);
    const char *start = strstr(k, "/PS5-Cleanup-Sicherung");
    if (!start) return false;
    for (char *q = (char *)start + 1; *q; q++) {
        if (*q != '/') continue;
        *q = 0;
        const char *r = echt(a, wurzel, k);
        struct stat st;
        if (lstat(r, &st) != 0) { if (mkdir(r, 0777) != 0 && errno != EEXIST) return false; }
        else if (!S_ISDIR(st.st_mode)) return false;
        *q = '/';
    }
    return true;
}
/* von q nach z kopieren (z wird neu angelegt), Prüfsumme dabei; -1 = Fehler, -2 = abgebrochen (zugriff_sicherung_weiter) */
/* v != NULL (nur beim Sichern): scheitert das Öffnen der Quelle an fehlenden Rechten, einmal lesend als ihr Besitzer (zugriff_sicherung_als_besitzer) */
/* 1.9 (Konsolentest .102 19.12.2026, da_Chris86: "warum nur 14 MB/s", "soll der User stunden an der Sicherung sitzen"): vorher 64 KB je Schritt,
 * Lesen - Prüfsumme - Schreiben nacheinander, danach die Kopie noch einmal ganz gelesen und geprüft (die zweite Prüfung las nach fsync meist aus
 * dem Arbeitsspeicher, nicht von der Platte) - eine 17,6 GB-Datei brauchte über 15 Minuten, Abbrechen wartete auf ihr Ende. Jetzt: Stücke zu
 * 4 MB, die Prüfsumme rechnet ein eigener Faden, während das Stück geschrieben und das nächste gelesen wird; nach jedem Stück fragt
 * zugriff_sicherung_weiter (Fortschritt, Abbrechen in unter einer Sekunde - die halbe Kopie wird gelöscht). */
#define KOPIE_STUECK (4u << 20)
typedef struct { pthread_mutex_t m; pthread_cond_t c; si_sha sha; const unsigned char *p; size_t n; int auftrag; } sha_helfer;   /* auftrag: 0 frei, 1 rechnen, 2 ende */
static void *sha_faden(void *x)
{
    sha_helfer *h = x;
    pthread_mutex_lock(&h->m);
    for (;;) {
        while (h->auftrag == 0) pthread_cond_wait(&h->c, &h->m);
        if (h->auftrag == 2) break;
        const unsigned char *p = h->p; size_t n = h->n;
        pthread_mutex_unlock(&h->m);
        sha_dazu(&h->sha, p, n);
        pthread_mutex_lock(&h->m);
        h->auftrag = 0; pthread_cond_broadcast(&h->c);
    }
    pthread_mutex_unlock(&h->m);
    return NULL;
}
static ssize_t lies_voll(int fd, unsigned char *p, size_t n)   /* bis n Byte oder Dateiende; -1 = Fehler */
{
    size_t g = 0;
    while (g < n) { ssize_t m = read(fd, p + g, n - g); if (m < 0) { if (errno == EINTR) continue; return -1; } if (m == 0) break; g += (size_t)m; }
    return (ssize_t)g;
}
/* Quelle: eine einfache Datei (fd) oder ein Abschnitt im Archiv (basis, ab Versatz, rest Byte) */
typedef struct { int fd; char basis[800]; long long pos, rest; int teil_nr; bool geliehen; bool begrenzt; long long bis; } quelle;   /* begrenzt: Datei nur bis "bis" lesen (1.9) */
/* 1.9 (20.12.2026): der zuletzt gelesene Teil eines Archivs bleibt offen, solange nacheinander zurückgeholt wird (je Datei öffnen kostete
 * auf der .102 merklich Zeit); jeder andere Befehl schließt ihn (zugriff_sicherung_befehl) */
static char TEIL_OFFEN_NAME[860]; static int TEIL_OFFEN_FD = -1;
static void teil_offen_zu(void) { if (TEIL_OFFEN_FD >= 0) close(TEIL_OFFEN_FD); TEIL_OFFEN_FD = -1; TEIL_OFFEN_NAME[0] = 0; }
static int teil_offen(const char *name)
{
    if (TEIL_OFFEN_FD >= 0 && !strcmp(TEIL_OFFEN_NAME, name)) return TEIL_OFFEN_FD;
    teil_offen_zu();
    int fd = open(name, O_RDONLY | O_NOFOLLOW);
    if (fd >= 0 && strlen(name) < sizeof TEIL_OFFEN_NAME) { TEIL_OFFEN_FD = fd; snprintf(TEIL_OFFEN_NAME, sizeof TEIL_OFFEN_NAME, "%s", name); }
    return fd;
}
/* 1.9 (20.12.2026): Zeiten beim Zurückholen je Eintrag (ms), SITE SICHERUNG-SYNC liest und leert sie */
static long long ZT_N, ZT_PRUEF, ZT_SYNC, ZT_KOPIE, ZT_ABLEGEN;
static long long zt_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000; }
static ssize_t q_lies(quelle *q, unsigned char *p, size_t n)
{
    if (!q->basis[0] && q->begrenzt) {   /* 1.9 (20.12.2026): nur so viel, wie beim Start da war - wächst die Datei weiter, bleibt das Archiv richtig */
        if ((long long)n > q->bis) n = (size_t)q->bis;
        ssize_t r = n ? lies_voll(q->fd, p, n) : 0;
        if (r > 0) q->bis -= r;
        return r;
    }
    if (!q->basis[0]) return lies_voll(q->fd, p, n);
    size_t g = 0;
    while (g < n && q->rest > 0) {
        int nr = (int)(q->pos / TEIL_MAX) + 1; long long off = q->pos % TEIL_MAX;
        if (q->fd < 0 || nr != q->teil_nr) {
            if (q->fd >= 0 && !q->geliehen) close(q->fd);
            char b[860]; teil_name(b, sizeof b, q->basis, nr, false); q->teil_nr = nr;
            if (q->geliehen) { q->fd = teil_offen(b); q->geliehen = q->fd >= 0 && q->fd == TEIL_OFFEN_FD; }   /* nicht im Speicher: eigenes */
            else q->fd = open(b, O_RDONLY | O_NOFOLLOW);
            if (q->fd < 0) return -1;
        }
        size_t m = n - g; if ((long long)m > q->rest) m = (size_t)q->rest; if ((long long)m > TEIL_MAX - off) m = (size_t)(TEIL_MAX - off);
        ssize_t r = pread(q->fd, p + g, m, (off_t)off);
        if (r < 0) { if (errno == EINTR) continue; return -1; }
        if (r == 0) { errno = EIO; return -1; }   /* Archiv kürzer als die Inhaltsliste sagt */
        g += (size_t)r; q->pos += r; q->rest -= r;
    }
    return (ssize_t)g;
}
/* 1.9: Protokolldatei eines Programms (Name enthält ".log", Groß/Klein egal: debug.log, app.log.1) */
static bool protokolldatei(const char *pfad)
{
    const char *n = strrchr(pfad, '/'); n = n ? n + 1 : pfad;
    for (; *n; n++) if (n[0] == '.' && (n[1] | 32) == 'l' && (n[2] | 32) == 'o' && (n[3] | 32) == 'g' && (n[4] == 0 || n[4] == '.')) return true;
    return false;
}
/* "<…/X.tar>?ps5c@<versatz>:<größe>" - eine Datei im Archiv (so übergibt der Kern Quellen beim Zurückholen) */
static bool archiv_spez(arena *a, const char *s, const char **basis, long long *versatz, long long *groesse)
{
    const char *m = s ? strstr(s, ".tar?ps5c@") : NULL;
    if (!m) return false;
    *basis = a_kopie_n(a, s, (size_t)(m - s) + 4);
    return sscanf(m + 10, "%lld:%lld", versatz, groesse) == 2 && *versatz >= 0 && *groesse >= 0;
}
/* Ziel: Datei (fd) oder das offene Archiv */
static struct { int fd; char basis[800]; int teil_nr; long long im_teil, pos; bool offen; } AW = { -1, "", 0, 0, 0, false };
static bool aw_teil_auf(void) { char b[860]; AW.fd = open(teil_name(b, sizeof b, AW.basis, AW.teil_nr, true), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600); AW.im_teil = 0; return AW.fd >= 0; }
static bool aw_schreib(const unsigned char *p, size_t n)
{
    while (n) {
        if (AW.im_teil >= TEIL_MAX) {
            bool ok = fsync(AW.fd) == 0; if (close(AW.fd) != 0) ok = false; AW.fd = -1;
            if (!ok) return false;
            AW.teil_nr++; if (!aw_teil_auf()) return false;
        }
        size_t m = n; if ((long long)m > TEIL_MAX - AW.im_teil) m = (size_t)(TEIL_MAX - AW.im_teil);
        ssize_t x = write(AW.fd, p, m);
        if (x < 0 && errno == EINTR) continue;
        if (x <= 0) return false;
        p += x; n -= (size_t)x; AW.im_teil += x; AW.pos += x;
    }
    return true;
}
static void aw_verwerfen(void)
{
    if (AW.fd >= 0) close(AW.fd);
    AW.fd = -1;
    for (int i = 1; AW.basis[0] && i <= AW.teil_nr; i++) { char b[860]; unlink(teil_name(b, sizeof b, AW.basis, i, true)); }
    AW.offen = false;
}
static bool aw_fertig(int *teile)
{
    static const unsigned char null[1024];
    if (!aw_schreib(null, sizeof null)) return false;   /* Ende des tar-Archivs: zwei leere Blöcke */
    bool ok = fsync(AW.fd) == 0; if (close(AW.fd) != 0) ok = false; AW.fd = -1;
    if (!ok) return false;
    for (int i = 1; i <= AW.teil_nr; i++) { char x[860], y[860]; if (rename(teil_name(x, sizeof x, AW.basis, i, true), teil_name(y, sizeof y, AW.basis, i, false)) != 0) return false; }
    *teile = AW.teil_nr; AW.offen = false;
    return true;
}
/* tar-Kopf (ustar; lange Namen, große Dateien und große Kennungen über einen pax-Kopf davor) */
static size_t pax_satz(char *b, size_t bn, const char *k, const char *v)
{
    size_t inhalt = strlen(k) + strlen(v) + 3, l = inhalt + 1;
    for (;;) { char t[24]; size_t d = (size_t)snprintf(t, sizeof t, "%zu", l); if (d + inhalt == l) break; l = d + inhalt; }
    int r = snprintf(b, bn, "%zu %s=%s\n", l, k, v);
    return r > 0 && (size_t)r < bn ? (size_t)r : 0;
}
static void tar_feld(unsigned char *h, int ab, int w, unsigned long long v) { char t[24]; snprintf(t, sizeof t, "%0*llo", w - 1, v); memcpy(h + ab, t, (size_t)w - 1); h[ab + w - 1] = 0; }
static void tar_pruef(unsigned char *h)
{
    memset(h + 148, ' ', 8);
    unsigned s = 0; for (int i = 0; i < 512; i++) s += h[i];
    char t[8]; snprintf(t, sizeof t, "%06o", s & 0777777); memcpy(h + 148, t, 6); h[154] = 0; h[155] = ' ';
}
static bool tar_null(long long n) { static const unsigned char z[512]; size_t p = (size_t)((512 - n % 512) % 512); return p == 0 || aw_schreib(z, p); }
static bool tar_kopf(const char *pfad, bool ordner, long long groesse, unsigned mo, unsigned uid, unsigned gid, long long zeit)
{
    const char *name = pfad[0] == '/' ? pfad + 1 : pfad;
    char nm[1100]; snprintf(nm, sizeof nm, "%s%s", name, ordner ? "/" : "");
    bool gross = groesse > 077777777777LL, kenn = uid > 07777777 || gid > 07777777;
    unsigned char h[512];
    if (strlen(nm) > 99 || gross || kenn) {
        char rec[2600]; size_t rl = 0, x;
        x = pax_satz(rec + rl, sizeof rec - rl, "path", nm);
        if (!x) return false;
        rl += x;
        char v[32];
        if (gross) { snprintf(v, sizeof v, "%lld", groesse); x = pax_satz(rec + rl, sizeof rec - rl, "size", v); if (!x) return false; rl += x; }
        if (uid > 07777777) { snprintf(v, sizeof v, "%u", uid); x = pax_satz(rec + rl, sizeof rec - rl, "uid", v); if (!x) return false; rl += x; }
        if (gid > 07777777) { snprintf(v, sizeof v, "%u", gid); x = pax_satz(rec + rl, sizeof rec - rl, "gid", v); if (!x) return false; rl += x; }
        memset(h, 0, sizeof h);
        memcpy(h, "PaxHeaders/ps5cleanup", 21);
        tar_feld(h, 100, 8, 0644); tar_feld(h, 108, 8, 0); tar_feld(h, 116, 8, 0); tar_feld(h, 124, 12, rl); tar_feld(h, 136, 12, (unsigned long long)(zeit > 0 ? zeit : 0));
        h[156] = 'x'; memcpy(h + 257, "ustar", 6); memcpy(h + 263, "00", 2);
        tar_pruef(h);
        if (!aw_schreib(h, 512) || !aw_schreib((const unsigned char *)rec, rl) || !tar_null((long long)rl)) return false;
    }
    memset(h, 0, sizeof h);
    memcpy(h, nm, strlen(nm) > 99 ? 99 : strlen(nm));
    tar_feld(h, 100, 8, mo & 07777); tar_feld(h, 108, 8, uid > 07777777 ? 0 : uid); tar_feld(h, 116, 8, gid > 07777777 ? 0 : gid);
    tar_feld(h, 124, 12, gross ? 0 : (unsigned long long)groesse); tar_feld(h, 136, 12, (unsigned long long)(zeit > 0 ? zeit : 0));
    h[156] = ordner ? '5' : '0'; memcpy(h + 257, "ustar", 6); memcpy(h + 263, "00", 2);
    tar_pruef(h);
    return aw_schreib(h, 512);
}
/* Kopieren: Quelle -> Datei (fo >= 0) bzw. offenes Archiv (fo < 0); Stücke zu 4 MB, Prüfsumme im eigenen Faden, nach jedem Stück
 * zugriff_sicherung_weiter (Fortschritt/Abbrechen). -1 = Fehler (errno), -2 = abgebrochen. Schließt nichts. */
static long long kopieren_kern(quelle *q, int fo, char hex[65])
{
    /* 1.9 (20.12.2026, Zurückholen zäh): Puffer nur so groß wie die Datei (kleine Dateien: kein 4-MB-Puffer je Datei) */
    long long gr = -1;
    if (q->basis[0]) gr = q->rest; else if (q->begrenzt) gr = q->bis; else { struct stat sq; if (q->fd >= 0 && fstat(q->fd, &sq) == 0 && S_ISREG(sq.st_mode)) gr = (long long)sq.st_size; }
    size_t stueck = gr >= 0 && gr < (long long)KOPIE_STUECK ? (size_t)gr + 1 : KOPIE_STUECK;   /* +1: das Ende zeigt sich schon im ersten Lesen */
    unsigned char *puf[2] = { malloc(stueck), malloc(stueck) };
    if (!puf[0] || !puf[1]) { free(puf[0]); free(puf[1]); errno = ENOMEM; return -1; }
    sha_helfer h; memset(&h, 0, sizeof h); sha_an(&h.sha);
    pthread_mutex_init(&h.m, NULL); pthread_cond_init(&h.c, NULL);
    pthread_t t; bool faden = false;
    long long n = 0; bool ok = true, ab = false; int cur = 0, fehler = 0;
    ssize_t m = q_lies(q, puf[0], stueck);
    if (m < 0) { ok = false; fehler = errno; }
    /* Prüfsummen-Faden nur, wenn die Datei mehr als ein Stück hat - bei kleinen Dateien kostet er mehr, als er bringt; ohne Faden rechnet
     * dieser Faden die Prüfsumme (gleich richtig) */
    if (ok && (size_t)m == stueck && stueck == KOPIE_STUECK) faden = pthread_create(&t, NULL, sha_faden, &h) == 0;
    while (ok && m > 0) {
        if (faden) { pthread_mutex_lock(&h.m); h.p = puf[cur]; h.n = (size_t)m; h.auftrag = 1; pthread_cond_broadcast(&h.c); pthread_mutex_unlock(&h.m); }
        else sha_dazu(&h.sha, puf[cur], (size_t)m);
        if (fo < 0) { if (!aw_schreib(puf[cur], (size_t)m)) { ok = false; fehler = errno ? errno : EIO; } }
        else for (ssize_t w = 0; w < m; ) { ssize_t x = write(fo, puf[cur] + w, (size_t)(m - w)); if (x < 0 && errno == EINTR) continue; if (x <= 0) { ok = false; fehler = errno; break; } w += x; }
        ssize_t m2 = ok ? q_lies(q, puf[1 - cur], stueck) : 0;
        if (m2 < 0) { ok = false; fehler = errno; }
        if (faden) { pthread_mutex_lock(&h.m); while (h.auftrag == 1) pthread_cond_wait(&h.c, &h.m); pthread_mutex_unlock(&h.m); }
        if (!ok) break;
        n += m;
        if (zugriff_sicherung_weiter && !zugriff_sicherung_weiter(n)) { ab = true; break; }
        cur = 1 - cur; m = m2;
    }
    if (faden) { pthread_mutex_lock(&h.m); h.auftrag = 2; pthread_cond_broadcast(&h.c); pthread_mutex_unlock(&h.m); pthread_join(t, NULL); }
    pthread_cond_destroy(&h.c); pthread_mutex_destroy(&h.m);
    free(puf[0]); free(puf[1]);
    if (ab) return -2;
    if (!ok) { errno = fehler; return -1; }
    sha_ende(&h.sha, hex);
    return n;
}
/* von q (Datei oder "…X.tar?ps5c@versatz:größe") nach z kopieren (z wird neu angelegt), Prüfsumme dabei; -1 = Fehler, -2 = abgebrochen */
/* v != NULL (nur beim Sichern): scheitert das Öffnen der Quelle an fehlenden Rechten, einmal lesend als ihr Besitzer (zugriff_sicherung_als_besitzer) */
/* sync: die Kopie gleich auf die Platte zwingen (fsync); beim Zurückholen nicht - dort sorgt SITE SICHERUNG-SYNC einmal je Eintrag dafür */
/* 1.9 (20.12.2026): Besitzer, Rechte und Zeit gleich an der offenen Kopie setzen (vorher chown/chmod/utimes je über den ganzen Pfad) */
typedef struct { bool an, besitzer; unsigned mo, u, g; long long zeit; } zmeta;
static long long kopieren_von_m(arena *a, const char *v, const char *q, const char *z, char hex[65], bool sync, const zmeta *me)
{
    quelle qu; memset(&qu, 0, sizeof qu); qu.fd = -1;
    const char *basis; long long ab, gr;
    if (archiv_spez(a, q, &basis, &ab, &gr)) { snprintf(qu.basis, sizeof qu.basis, "%s", basis); qu.pos = ab; qu.rest = gr; qu.geliehen = me != NULL; }
    else {
        qu.fd = open(q, O_RDONLY | O_NOFOLLOW);
        if (qu.fd < 0 && v && (errno == EACCES || errno == EPERM) && zugriff_sicherung_als_besitzer) {
            int e = errno;
            qu.fd = zugriff_sicherung_als_besitzer(a, v, q);
            if (qu.fd < 0) errno = e;
        }
        if (qu.fd < 0) return -1;
    }
    int fo = open(z, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
    if (fo < 0) { int e = errno; if (qu.fd >= 0) close(qu.fd); errno = e; return -1; }
    long long n = kopieren_kern(&qu, fo, hex);
    int fehler = errno;
    if (n >= 0 && qu.basis[0] && qu.rest != 0) { n = -1; fehler = EIO; }
    if (n >= 0 && sync && fsync(fo) != 0) { n = -1; fehler = errno; }
    bool rechte_fehler = false;
    if (n >= 0 && me && me->an) {
        if ((me->besitzer && fchown(fo, (uid_t)me->u, (gid_t)me->g) != 0) || fchmod(fo, (mode_t)(me->mo & 07777)) != 0) { n = -1; fehler = errno; rechte_fehler = true; }
        else { struct timeval tv[2] = { { (time_t)me->zeit, 0 }, { (time_t)me->zeit, 0 } }; futimes(fo, tv); }   /* Zeit: scheitert das, bleibt die Datei richtig */
    }
    if (close(fo) != 0 && n >= 0) { n = -1; fehler = errno; }
    if (qu.fd >= 0 && !qu.geliehen) close(qu.fd);
    if (n < 0) { unlink(z); errno = fehler; if (rechte_fehler) return -3; }
    return n;
}
static long long kopieren_von(arena *a, const char *v, const char *q, const char *z, char hex[65], bool sync)
{
    return kopieren_von_m(a, v, q, z, hex, sync, NULL);
}
#endif

/* befehl/pfad wie zugriff.h; besitzer: Besitzer beim Zurückholen setzen (am PC ohne Verwalterrechte aus) */
antwort zugriff_sicherung_befehl(arena *a, const char *wurzel, const char *befehl, const char *pfad, bool besitzer)
{
#ifdef KERN_LOESCHEN
    if (strcmp(befehl, BEF_ZURUECK_DATEI) != 0 && strcmp(befehl, BEF_ZURUECK_ORDNER) != 0) teil_offen_zu();   /* 1.9 (20.12.2026) */
#endif
    if (!pfad) return A(a, 501, "501 kein Pfad");
    if (strcmp(befehl, BEF_STAT_FRAGE) == 0) {
        if (!pfad_sauber(pfad)) return A(a, 550, "550 Pfad nicht erlaubt");
        struct stat st;
        if (lstat(echt(a, wurzel, pfad), &st) != 0) {   /* Prüfung 700 P3-5: nur "gibt es nicht" heißt 550 - ein Lesefehler ist kein "fehlt" */
            int e = errno;
            /* NEU 1.9 (Härtetest .102 19.12.2026): privater Ort eines Programms - einmal als sein Besitzer ansehen (gesetzt für STAT? und
             * SICHERN-DATEI, nur lesend); "gibt es nicht" als Besitzer ist ein echtes 550 (Prüfung 705 P3-1) */
            int b = (e == EACCES || e == EPERM) && zugriff_sicherung_stat_als_besitzer ? zugriff_sicherung_stat_als_besitzer(a, pfad, echt(a, wurzel, pfad), &st) : -1;
            if (b == -2) return A(a, 550, "550 nicht da");
            if (b == 0) {}
            else { errno = e; return errno == ENOENT || errno == ENOTDIR ? A(a, 550, "550 nicht da") : A(a, 451, VERB(a, "451 nicht lesbar (", strerror(errno), ")")); }
        }
        if (S_ISLNK(st.st_mode)) return A(a, 550, "550 Verknüpfung");
        return stat_antwort(a, &st);
    }
    if (strcmp(befehl, BEF_SHA_FRAGE) == 0) return zugriff_sicherung_sha(a, wurzel, pfad);
    if (strcmp(befehl, BEF_FREI_FRAGE) == 0) {   /* NEU 1.9: freier Platz auf einem Ziel - nur lesen */
        const char *r;
        if (beginnt(pfad, "/mnt/usb")) r = pfad + 8; else if (beginnt(pfad, "/mnt/ext")) r = pfad + 8; else return A(a, 550, "550 kein Laufwerk");
        if (*r < '0' || *r > '9') return A(a, 550, "550 kein Laufwerk");
        while (*r >= '0' && *r <= '9') r++;
        if (*r) return A(a, 550, "550 kein Laufwerk");
        struct stat st, mst;
        if (lstat(echt(a, wurzel, pfad), &st) != 0 || !S_ISDIR(st.st_mode)) return A(a, 550, "550 nicht da");
        /* nur ein eingehängtes Laufwerk (ein leerer Ordner /mnt/usb0 läge auf dem System - dessen Platz gilt nicht). Am PC (Testbaum,
         * besitzer = false) gibt es keine Einhängepunkte */
        if (besitzer && (lstat(echt(a, wurzel, "/mnt"), &mst) != 0 || mst.st_dev == st.st_dev)) return A(a, 550, "550 nicht eingehängt");
        struct statvfs v;
        if (statvfs(echt(a, wurzel, pfad), &v) != 0) return A(a, 550, "550 nicht lesbar");
        return A(a, 200, a_fmt(a, "200 %lld", (long long)v.f_bavail * (long long)v.f_frsize));
    }
    if (strcmp(befehl, BEF_DB_ZEILEN_FRAGE) == 0 || strcmp(befehl, BEF_DB_EINTRAGEN) == 0) {
        bool ein = strcmp(befehl, BEF_DB_EINTRAGEN) == 0;
#ifndef KERN_LOESCHEN
        if (ein) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
        const char *art = db_teil(a, pfad, 0), *db = db_teil(a, pfad, 1), *sl = db_teil(a, pfad, 2), *sql = ein ? db_rest(pfad, 3) : NULL;
        if (!art || !db || !sl || !*sl || (ein && !sql) || !zugriff_sicherung_db_ok(art, db)) return A(a, 550, "550 Liste nicht erlaubt");
        if (!zugriff_sicherung_db) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
        return zugriff_sicherung_db(a, art, echt(a, wurzel, db), sl, sql);
    }
    if (strcmp(befehl, BEF_PKG_INSTALL) == 0) {   /* NEU 1.9: nur eine app.pkg aus der Sicherung, Kennung muss zum Ordner passen */
#ifndef KERN_LOESCHEN
        return A(a, 502, "502 in dieser Fassung nicht eingebaut");
#else
        const char *pkg = db_teil(a, pfad, 0), *k = db_teil(a, pfad, 1);
        size_t pl = pkg ? strlen(pkg) : 0;
        if (!pkg || !kennung_ok(k) || !zugriff_sicherung_ablage_ok(pkg) || pl < 18 || strcmp(pkg + pl - 8, "/app.pkg") != 0
            || strncmp(pkg + pl - 17, k, 9) != 0 || pkg[pl - 18] != '/') return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, pkg, true)) return A(a, 550, "550 Verknüpfung im Pfad");
        if (!zugriff_pkg_installieren) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
        return zugriff_pkg_installieren(a, echt(a, wurzel, pkg), k);
#endif
    }
    if (strcmp(befehl, BEF_KACHEL_EINTRAGEN) == 0) {   /* NEU 1.9: eine zurückgeholte Tool-Kachel - ihre Dateien liegen schon da */
#ifndef KERN_LOESCHEN
        return A(a, 502, "502 in dieser Fassung nicht eingebaut");
#else
        if (!pfad || !kennung_ok(pfad)) return A(a, 550, "550 Kennung nicht erlaubt");
        const char *pj = VERB(a, "/user/app/", pfad, "/sce_sys/param.json");
        struct stat st;
        if (!ohne_verknuepfung(wurzel, pj, true) || stat(echt(a, wurzel, pj), &st) != 0 || !S_ISREG(st.st_mode)) return A(a, 550, "550 keine Kachel-Dateien");
        if (!zugriff_kachel_eintragen) return A(a, 502, "502 in dieser Fassung nicht eingebaut");
        return zugriff_kachel_eintragen(a, pfad);
#endif
    }
#ifndef KERN_LOESCHEN
    (void)besitzer;
    return A(a, 502, "502 in dieser Fassung nicht eingebaut");
#else
    if (strcmp(befehl, BEF_SICHERN_DATEI) == 0) {   /* "<Konsole>\x1f<Ablage>" */
        const char *q = teil(a, pfad, 0), *z = teil(a, pfad, 1);
        if (!q || !z || !pfad_sauber(q) || !zugriff_sicherung_ablage_ok(z)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, q, true) || !ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        struct stat st;
        if (lstat(echt(a, wurzel, q), &st) != 0) {   /* Prüfung 705 P2-1: Datei in einem privaten Ordner - Angaben als Besitzer */
            int e = errno;
            if (!((e == EACCES || e == EPERM) && zugriff_sicherung_stat_als_besitzer && zugriff_sicherung_stat_als_besitzer(a, q, echt(a, wurzel, q), &st) == 0))
                return A(a, 550, a_fmt(a, "550 keine Datei (%s)", strerror(e)));
        }
        if (!S_ISREG(st.st_mode)) return A(a, 550, "550 keine Datei");
        if (!ablage_ordner(a, wurzel, z)) return A(a, 550, "550 Ordner der Sicherung nicht anlegbar");
        const char *rz = echt(a, wurzel, z), *tmp = VERB(a, rz, ".ps5c");
        char h1[65];
        long long n = kopieren_von(a, q, echt(a, wurzel, q), tmp, h1, true);   /* NEU 1.9: private Datei einmal als Besitzer lesen */
        if (n == -2) return A(a, 550, "550 abgebrochen");
        if (n < 0) return A(a, 550, a_fmt(a, "550 Kopieren fehlgeschlagen (%s)", strerror(errno)));
        if (rename(tmp, rz) != 0) { unlink(tmp); return A(a, 550, "550 Kopie ließ sich nicht ablegen"); }
        return A(a, 200, a_fmt(a, "200 %lld %s %o %u %u %lld", n, h1, (unsigned)(st.st_mode & 07777), (unsigned)st.st_uid, (unsigned)st.st_gid, (long long)st.st_mtime));
    }
    if (strcmp(befehl, BEF_ARCHIV_AUF) == 0) {   /* NEU 1.9: "<…/staende/X.tar>" */
        size_t pl = strlen(pfad);
        if (!zugriff_sicherung_ablage_ok(pfad) || !strstr(pfad, "/staende/") || pl < 5 || strcmp(pfad + pl - 4, ".tar") || !ohne_verknuepfung(wurzel, pfad, true)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ablage_ordner(a, wurzel, pfad)) return A(a, 550, "550 Ordner der Sicherung nicht anlegbar");
        if (AW.offen) aw_verwerfen();
        const char *r = echt(a, wurzel, pfad);
        if (strlen(r) >= sizeof AW.basis) return A(a, 550, "550 Pfad zu lang");
        snprintf(AW.basis, sizeof AW.basis, "%s", r); AW.teil_nr = 1; AW.pos = 0;
        if (!aw_teil_auf()) return A(a, 550, a_fmt(a, "550 Archiv nicht anlegbar (%s)", strerror(errno)));
        AW.offen = true;
        return A(a, 200, "200 OK");
    }
    if (strcmp(befehl, BEF_ARCHIV_DAZU) == 0) {   /* NEU 1.9: "<Konsole>" */
        if (!AW.offen) return A(a, 550, "550 kein Archiv offen");
        const char *q = pfad;
        if (!pfad_sauber(q)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, q, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        struct stat st;
        if (lstat(echt(a, wurzel, q), &st) != 0) {   /* privater Ordner - Angaben als Besitzer (wie SICHERN-DATEI) */
            int e = errno;
            if (!((e == EACCES || e == EPERM) && zugriff_sicherung_stat_als_besitzer && zugriff_sicherung_stat_als_besitzer(a, q, echt(a, wurzel, q), &st) == 0))
                return A(a, 550, a_fmt(a, "550 nicht lesbar (%s)", strerror(e)));
        }
        long long versatz;
        if (S_ISDIR(st.st_mode)) {
            if (!tar_kopf(q, true, 0, (unsigned)st.st_mode, (unsigned)st.st_uid, (unsigned)st.st_gid, (long long)st.st_mtime)) return A(a, 550, a_fmt(a, "550 Archiv nicht schreibbar (%s)", strerror(errno)));
            versatz = AW.pos;
            return A(a, 200, a_fmt(a, "200 %lld d %o %u %u %lld", versatz, (unsigned)(st.st_mode & 07777), (unsigned)st.st_uid, (unsigned)st.st_gid, (long long)st.st_mtime));
        }
        if (!S_ISREG(st.st_mode)) return A(a, 550, "550 keine Datei");
        quelle qu; memset(&qu, 0, sizeof qu);
        qu.fd = open(echt(a, wurzel, q), O_RDONLY | O_NOFOLLOW);
        if (qu.fd < 0 && (errno == EACCES || errno == EPERM) && zugriff_sicherung_als_besitzer) { int e = errno; qu.fd = zugriff_sicherung_als_besitzer(a, q, echt(a, wurzel, q)); if (qu.fd < 0) errno = e; }
        if (qu.fd < 0) return A(a, 550, a_fmt(a, "550 nicht lesbar (%s)", strerror(errno)));
        if (!tar_kopf(q, false, (long long)st.st_size, (unsigned)st.st_mode, (unsigned)st.st_uid, (unsigned)st.st_gid, (long long)st.st_mtime)) { int e = errno; close(qu.fd); return A(a, 550, a_fmt(a, "550 Archiv nicht schreibbar (%s)", strerror(e))); }
        versatz = AW.pos;
        char h[65];
        qu.begrenzt = true; qu.bis = (long long)st.st_size;   /* 1.9 (.102 20.12.2026): genau die Größe aus dem Kopf des Archivs */
        long long n = kopieren_kern(&qu, -1, h);
        int e = errno; struct stat s2; bool anders = fstat(qu.fd, &s2) == 0 && (s2.st_size != st.st_size || s2.st_mtime != st.st_mtime); close(qu.fd);
        if (n == -2) return A(a, 550, "550 abgebrochen");
        if (n < 0) return A(a, 550, a_fmt(a, "550 Kopieren fehlgeschlagen (%s)", strerror(e)));
        if (n != (long long)st.st_size) return A(a, 550, "550 Datei wurde beim Kopieren kürzer (läuft das Programm noch?)");
        /* 1.9 (.102 20.12.2026, ShadowMount debug.log): ein Programm schreibt während des Sicherns in seine Protokolldatei - das Archiv
         * hat den Stand vom Start, das reicht für ein Protokoll. Jede andere Datei, die sich dabei ändert, ist kein sauberer Stand. */
        bool prot = anders && protokolldatei(q);
        if (anders && !prot) return A(a, 550, "550 Datei hat sich beim Kopieren geändert (läuft das Programm noch?)");
        if (!tar_null(n)) return A(a, 550, a_fmt(a, "550 Archiv nicht schreibbar (%s)", strerror(errno)));
        return A(a, 200, a_fmt(a, "200 %lld %lld %s %o %u %u %lld%s", versatz, n, h, (unsigned)(st.st_mode & 07777), (unsigned)st.st_uid, (unsigned)st.st_gid, (long long)st.st_mtime, prot ? " P" : ""));
    }
    if (strcmp(befehl, BEF_ARCHIV_ZU) == 0) {   /* NEU 1.9 */
        if (!AW.offen) return A(a, 550, "550 kein Archiv offen");
        int teile = 0;
        if (!aw_fertig(&teile)) { int e = errno; aw_verwerfen(); return A(a, 550, a_fmt(a, "550 Archiv nicht abschließbar (%s)", strerror(e))); }
        return A(a, 200, a_fmt(a, "200 %d", teile));
    }
    if (strcmp(befehl, BEF_ARCHIV_WEG) == 0) { if (AW.offen) aw_verwerfen(); return A(a, 200, "200 OK"); }   /* NEU 1.9 */
    if (strcmp(befehl, BEF_ARCHIV_HOLEN) == 0) {   /* NEU 1.9: "<X.tar?ps5c@versatz:größe>\x1f<Ziel in der Sicherung>\x1f<sha256>" */
        const char *q = teil(a, pfad, 0), *z = teil(a, pfad, 1), *soll = teil(a, pfad, 2), *basis; long long ab, gr;
        if (!q || !z || !soll || !archiv_spez(a, q, &basis, &ab, &gr) || !zugriff_sicherung_ablage_ok(basis) || !zugriff_sicherung_ablage_ok(z)
            || !ohne_verknuepfung(wurzel, basis, true) || !ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ablage_ordner(a, wurzel, z)) return A(a, 550, "550 Ordner der Sicherung nicht anlegbar");
        char h1[65];
        long long n = kopieren_von(a, NULL, echt(a, wurzel, q), echt(a, wurzel, z), h1, true);
        if (n == -2) return A(a, 550, "550 abgebrochen");
        if (n < 0) return A(a, 550, a_fmt(a, "550 Kopieren fehlgeschlagen (%s)", strerror(errno)));
        if (strcmp(h1, soll) != 0) { unlink(echt(a, wurzel, z)); return A(a, 550, "550 Datei in der Sicherung ist beschädigt (Prüfsumme)"); }
        return A(a, 200, a_fmt(a, "200 %lld", n));
    }
    if (strcmp(befehl, BEF_SICHERUNG_ORDNER) == 0) {   /* NEU 1.9 */
        if (!zugriff_sicherung_ablage_ok(pfad) || !ohne_verknuepfung(wurzel, pfad, true)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ablage_ordner(a, wurzel, VERB(a, pfad, "/x"))) return A(a, 550, "550 Ordner der Sicherung nicht anlegbar");
        return A(a, 200, "200 OK");
    }
    if (strcmp(befehl, BEF_SICHERUNG_ERSETZEN) == 0) {   /* NEU 1.9: "<neu>\x1f<Ziel>" */
        const char *q = teil(a, pfad, 0), *z = teil(a, pfad, 1);
        bool merk = merkliste_ok(q, ".neu") && merkliste_ok(z, ".txt");   /* 1.9: auch die Merkliste fürs Programmlesen */
        if (!q || !z || (!merk && (!zugriff_sicherung_ablage_ok(q) || !zugriff_sicherung_ablage_ok(z)))) return A(a, 550, "550 Pfad nicht erlaubt");
        const char *qs = strrchr(q, '/'), *zs = strrchr(z, '/');
        if (qs - q != zs - z || strncmp(q, z, (size_t)(qs - q)) != 0) return A(a, 550, "550 nicht im selben Ordner");
        if (!ohne_verknuepfung(wurzel, q, true) || !ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        struct stat st;
        if (lstat(echt(a, wurzel, q), &st) != 0 || !S_ISREG(st.st_mode)) return A(a, 550, "550 keine Datei");
        if (lstat(echt(a, wurzel, z), &st) == 0 && !S_ISREG(st.st_mode)) return A(a, 550, "550 dort liegt keine Datei");
        if (rename(echt(a, wurzel, q), echt(a, wurzel, z)) != 0) return A(a, 550, a_fmt(a, "550 Umbenennen fehlgeschlagen (%s)", strerror(errno)));
        return A(a, 200, "200 OK");
    }
    if (strcmp(befehl, BEF_SICHERUNG_WEG) == 0) {   /* NEU 1.9: nur alte Stände und liegengebliebene .neu-Dateien der Sicherung */
        size_t pl = strlen(pfad);
        bool stand = strstr(pfad, "/staende/") != NULL, neu = pl > 4 && !strcmp(pfad + pl - 4, ".neu");
        /* NEU 1.9 (da_Chris86 20.12.2026 "Sicherung löschen"): die ganze Sicherung einer Konsole - genau ".../PS5-Cleanup-Sicherung/PS5-<Kennung>" */
        const char *sw = strstr(pfad, "/PS5-Cleanup-Sicherung/PS5-");
        bool ganz = sw && !strchr(sw + strlen("/PS5-Cleanup-Sicherung/"), '/') && sw[strlen("/PS5-Cleanup-Sicherung/PS5-")] != 0;
        bool merk = merkliste_ok(pfad, ".neu");   /* 1.9: eine liegengebliebene neue Merkliste */
        if (!merk && (!zugriff_sicherung_ablage_ok(pfad) || (!stand && !neu && !ganz))) return A(a, 550, "550 Pfad nicht erlaubt");
        if (ganz && AW.offen) aw_verwerfen();
        if (!ohne_verknuepfung(wurzel, pfad, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        if (stand && pl > 4 && !strcmp(pfad + pl - 4, ".tar")) {   /* NEU 1.9: Archiv - alle Teile (auch unfertige) */
            const char *r = echt(a, wurzel, pfad); int fehler = 0, weg = 0;
            if (AW.offen && !strcmp(AW.basis, r)) aw_verwerfen();
            for (int i = 1; i < 10000; i++) {
                char x[860], y[860]; struct stat st; bool da1 = lstat(teil_name(x, sizeof x, r, i, false), &st) == 0, da2 = lstat(teil_name(y, sizeof y, r, i, true), &st) == 0;
                if (!da1 && !da2) break;
                if (da1) { if (unlink(x) != 0) fehler++; else weg++; }
                if (da2) { if (unlink(y) != 0) fehler++; else weg++; }
            }
            return fehler ? A(a, 550, a_fmt(a, "550 %d Teile ließen sich nicht löschen", fehler)) : A(a, 200, weg ? "200 OK" : "200 nicht da");
        }
        struct stat st;
        if (lstat(echt(a, wurzel, pfad), &st) != 0) return A(a, 200, "200 nicht da");
        int fehler = 0;
        weg_baum(echt(a, wurzel, pfad), 0, &fehler);
        return fehler ? A(a, 550, a_fmt(a, "550 %d Teile ließen sich nicht löschen", fehler)) : A(a, 200, "200 OK");
    }
    if (strcmp(befehl, BEF_ZURUECK_ORDNER) == 0) {   /* "<Konsole>\x1f<modus> <uid> <gid>" */
        const char *z = teil(a, pfad, 0), *m = teil(a, pfad, 1);
        unsigned mo, u, g;
        if (!z || !m || sscanf(m, "%o %u %u", &mo, &u, &g) != 3 || !zugriff_sicherung_zurueck_ok(z)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        const char *r = echt(a, wurzel, z);
        struct stat st;
        if (lstat(r, &st) == 0) {
            if (!S_ISDIR(st.st_mode)) return A(a, 550, "550 dort liegt eine Datei");
            /* Prüfung 706 P2-1: ein privater Ordner, den ein abgebrochener Lauf nur für PS5 Cleanup angelegt hat (root:0700), bekommt am Ende
             * doch noch Besitzer und Rechte wie gesichert - sonst käme die App nie mehr hinein */
            if (besitzer && st.st_uid == geteuid() && (st.st_mode & 07777) == 0700 && (uid_t)u != geteuid() && (mo & 0003) != 0003) return A(a, 200, "200 schon da, Rechte spaeter");   /* Prüfung 707 P3-2: nur wie selbst angelegt */
            return A(a, 200, "200 schon da");   /* ein vorhandener Ordner behält seine Rechte */
        }
        const char *erst = NULL;
        if (!zurueck_eltern_anlegen(a, wurzel, z, u, g, besitzer, &erst))   /* NEU 1.9: fehlende Zwischenordner (z. B. /user/data/homebrew) anlegen */
            return A(a, 550, a_fmt(a, "550 Zwischenordner nicht anlegbar (%s)", strerror(errno)));
        /* Prüfung 705 P2-2: ein privater Ordner (fremder Besitzer, für andere zu) ließe root nach dem Anlegen nicht mehr hinein - die
         * Dateien kämen nie zurück. Er entsteht deshalb zuerst nur für PS5 Cleanup (0700, root); Besitzer und Rechte setzt am Ende
         * ZURUECK-RECHTE, wenn alles darin liegt. */
        bool spaeter = besitzer && (uid_t)u != geteuid() && (mo & 0003) != 0003;
        if (mkdir(r, spaeter ? (mode_t)0700 : (mode_t)(mo & 07777)) != 0) { int e2 = errno; eltern_weg(a, wurzel, z, erst); return A(a, 550, a_fmt(a, "550 Ordner nicht anlegbar (%s)", strerror(e2))); }
        const char *ab = erst ? a_fmt(a, " ab %s", erst) : "";   /* Prüfung 776 P3-3: der Ablauf räumt beim Zurücknehmen auch die Ordner darüber wieder weg */
        if (spaeter) return A(a, 200, a_fmt(a, "200 angelegt, Rechte spaeter%s", ab));
        if ((besitzer && chown(r, (uid_t)u, (gid_t)g) != 0) || chmod(r, (mode_t)(mo & 07777)) != 0) { rmdir(r); eltern_weg(a, wurzel, z, erst); return A(a, 550, "550 Rechte nicht setzbar - Ordner wieder entfernt"); }
        return A(a, 200, a_fmt(a, "200 angelegt%s", ab));
    }
    if (strcmp(befehl, BEF_ZURUECK_ALT) == 0) {   /* NEU 2.1 (Prüfung 805 Nr. 4): "<Konsole>\x1f<weg|zurueck>" */
        const char *z = teil(a, pfad, 0), *m = teil(a, pfad, 1);
        if (!z || !m || (strcmp(m, "weg") && strcmp(m, "zurueck")) || !zugriff_sicherung_zurueck_ok(z) || !ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Pfad nicht erlaubt");
        const char *r = echt(a, wurzel, z), *alt = VERB(a, r, ALT_ENDE); struct stat st;
        if (lstat(alt, &st) != 0) return errno == ENOENT ? A(a, 200, "200 nichts aufgehoben") : A(a, 550, a_fmt(a, "550 %s", strerror(errno)));
        if ((m[0] == 'w' ? unlink(alt) : rename(alt, r)) != 0) return A(a, 550, a_fmt(a, "550 %s", strerror(errno)));
        return A(a, 200, "200 OK");
    }
    if (strcmp(befehl, BEF_ZURUECK_RECHTE) == 0) {   /* NEU 1.9 (Prüfung 705 P2-2): "<Konsole>\x1f<modus> <uid> <gid>" */
        const char *z = teil(a, pfad, 0), *m = teil(a, pfad, 1);
        unsigned mo, u, g;
        if (!z || !m || sscanf(m, "%o %u %u", &mo, &u, &g) != 3 || !zugriff_sicherung_zurueck_ok(z)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        const char *r = echt(a, wurzel, z);
        struct stat st;
        if (lstat(r, &st) != 0 || !S_ISDIR(st.st_mode)) return A(a, 550, "550 kein Ordner");
        if (st.st_uid != geteuid()) return A(a, 200, "200 nicht von PS5 Cleanup - bleibt");   /* nur eben selbst angelegte Ordner */
        if (chmod(r, (mode_t)(mo & 07777)) != 0 || (besitzer && chown(r, (uid_t)u, (gid_t)g) != 0))   /* erst Rechte (noch eigener Ordner), dann Besitzer */
            return A(a, 550, a_fmt(a, "550 Rechte nicht setzbar (%s)", strerror(errno)));
        return A(a, 200, "200 OK");
    }
    if (strcmp(befehl, BEF_SICHERUNG_SYNC) == 0) {   /* NEU 1.9 (20.12.2026): einmal je zurückgeholtem Eintrag alles auf die Platten */
        long long t0 = zt_us(); sync(); ZT_SYNC = zt_us() - t0;
        antwort r = A(a, 200, a_fmt(a, "200 ok %lld %lld %lld %lld %lld", ZT_N, ZT_PRUEF / 1000, ZT_KOPIE / 1000, ZT_ABLEGEN / 1000, ZT_SYNC / 1000));
        ZT_N = ZT_PRUEF = ZT_KOPIE = ZT_ABLEGEN = ZT_SYNC = 0;
        return r;
    }
    if (strcmp(befehl, BEF_ZURUECK_REST) == 0) {   /* NEU 1.9 (19.12.2026): nur genau "<Datei>.ps5c" - was ZURUECK-DATEI daneben schreibt */
        if (!zugriff_sicherung_zurueck_ok(pfad)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, pfad, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        const char *tmp = VERB(a, echt(a, wurzel, pfad), ".ps5c");
        struct stat st;
        if (lstat(tmp, &st) != 0) return A(a, 200, "200 nicht da");
        if (!S_ISREG(st.st_mode)) return A(a, 200, "200 keine Datei - bleibt");
        if (unlink(tmp) != 0) return A(a, 550, a_fmt(a, "550 nicht löschbar (%s)", strerror(errno)));
        return A(a, 200, "200 weg");
    }
    if (strcmp(befehl, BEF_ZURUECK_DATEI) == 0) {   /* "<Ablage>\x1f<Konsole>\x1f<modus> <uid> <gid> <zeit> <sha256>" */
        long long zt0 = zt_us(); ZT_N++;
        const char *q = teil(a, pfad, 0), *z = teil(a, pfad, 1), *m = teil(a, pfad, 2);
        unsigned mo, u, g; long long zeit; char soll[65];
        if (!q || !z || !m || sscanf(m, "%o %u %u %lld %64s", &mo, &u, &g, &zeit, soll) != 5 || strlen(soll) != 64
            || !zugriff_sicherung_ablage_ok(q) || !zugriff_sicherung_zurueck_ok(z)) return A(a, 550, "550 Pfad nicht erlaubt");
        if (!ohne_verknuepfung(wurzel, q, true) || !ohne_verknuepfung(wurzel, z, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
        const char *erst = NULL;   /* Prüfung 704 P3-3: bei einem Fehler danach gehen eben angelegte Zwischenordner wieder weg */
        {   struct stat sq;   /* Prüfung 703 P3-1: erst die Datei in der Sicherung prüfen, dann Zwischenordner anlegen (sonst blieben leere stehen) */
            const char *qb = q, *ab_b; long long ab_v, ab_g; char t1[860];
            if (archiv_spez(a, q, &ab_b, &ab_v, &ab_g)) qb = teil_name(t1, sizeof t1, ab_b, (int)(ab_v / TEIL_MAX) + 1, false);   /* 1.9: Teil des Archivs */
            if (lstat(echt(a, wurzel, qb), &sq) != 0) return A(a, 550, a_fmt(a, "550 Kopieren fehlgeschlagen (%s)", strerror(errno)));
            if (!S_ISREG(sq.st_mode)) return A(a, 550, "550 keine Datei in der Sicherung");
            if (!zurueck_eltern_anlegen(a, wurzel, z, u, g, besitzer, &erst)) return A(a, 550, a_fmt(a, "550 Zwischenordner nicht anlegbar (%s)", strerror(errno))); }
        const char *rz = echt(a, wurzel, z), *tmp = VERB(a, rz, ".ps5c");
        struct stat st;
        if (lstat(rz, &st) == 0 && !S_ISREG(st.st_mode)) return (eltern_weg(a, wurzel, z, erst), A(a, 550, "550 dort liegt keine Datei"));
        char h1[65];
        long long zt1 = zt_us(); ZT_PRUEF += zt1 - zt0;
        zmeta me = { true, besitzer, mo, u, g, zeit };
        long long n = kopieren_von_m(a, NULL, echt(a, wurzel, q), tmp, h1, false, &me);   /* 1.9 (20.12.2026): sync einmal je Eintrag */
        long long zt2 = zt_us(); ZT_KOPIE += zt2 - zt1;
        if (n == -2) return (eltern_weg(a, wurzel, z, erst), A(a, 550, "550 abgebrochen"));
        if (n == -3) return (eltern_weg(a, wurzel, z, erst), A(a, 550, "550 Rechte nicht setzbar - nichts zurückgeholt"));
        if (n < 0) return (eltern_weg(a, wurzel, z, erst), A(a, 550, a_fmt(a, "550 Kopieren fehlgeschlagen (%s)", strerror(errno))));
        if (strcmp(h1, soll) != 0) { unlink(tmp); return (eltern_weg(a, wurzel, z, erst), A(a, 550, "550 Datei in der Sicherung ist beschädigt (Prüfsumme) - nichts zurückgeholt")); }
        /* Besitzer, Rechte und Zeit hat kopieren_von_m schon an der offenen Datei gesetzt (1.9, 20.12.2026) */
        /* NEU 2.1 (Prüfung 805 Nr. 4): den bisherigen Stand aufheben. Liegt schon einer da (das letzte Zurückholen brach ab), ist er der ältere und bleibt */
        const char *alt = strlen(m) > 4 && !strcmp(m + strlen(m) - 4, " alt") && lstat(rz, &st) == 0 ? VERB(a, rz, ALT_ENDE) : NULL; struct stat sa;
        const bool auf = alt && lstat(alt, &sa) != 0;
        if (auf && rename(rz, alt) != 0) { unlink(tmp); return A(a, 550, a_fmt(a, "550 bisheriger Stand ließ sich nicht aufheben (%s)", strerror(errno))); }
        if (rename(tmp, rz) != 0) { if (auf) (void)!rename(alt, rz); unlink(tmp); return (eltern_weg(a, wurzel, z, erst), A(a, 550, "550 Datei ließ sich nicht ablegen")); }
        ZT_ABLEGEN += zt_us() - zt2;
        return A(a, 200, a_fmt(a, "200 %lld %s%s%s", n, h1, erst ? " ab " : "", erst ? erst : ""));
    }
    return A(a, 502, "502 no");
#endif
}

/* Prüfsumme einer Datei auf der Konsole oder in der Ablage (nur lesen): "200 <größe> <sha256>" */
antwort zugriff_sicherung_sha(arena *a, const char *wurzel, const char *pfad)
{
    if (!pfad_sauber(pfad)) return A(a, 550, "550 Pfad nicht erlaubt");
    if (!ohne_verknuepfung(wurzel, pfad, true)) return A(a, 550, "550 Verknüpfung auf dem Weg");
    char h[65];
    long long n = datei_sha(echt(a, wurzel, pfad), h);
    if (n < 0 && (errno == EACCES || errno == EPERM) && zugriff_sicherung_als_besitzer) {   /* Prüfung 706 P3-2: private Datei als Besitzer */
        int fd = zugriff_sicherung_als_besitzer(a, pfad, echt(a, wurzel, pfad));
        if (fd >= 0) n = datei_sha_fd(fd, h);
    }
    if (n < 0) return A(a, 550, "550 nicht lesbar");
    return A(a, 200, a_fmt(a, "200 %lld %s", n, h));
}
