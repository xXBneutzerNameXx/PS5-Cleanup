/* PS5 Cleanup 2.1 - PS4-Trophäen: alles, was Cleanup an Sonys Liste der PS4-Spiele tut (SITE PS4TR..., zugriff.h; F-116).
 * NEU 2.1 (Prüfung 808 P3-3): eigene Datei, damit test/kern/test_trophaeen.c genau diesen Code an einem nachgebauten Baum laufen lässt - bis dahin lief am PC
 * nur ein Nachbau davon. Aus plattform_ps5.c kommt allein, was die Konsole selbst tut: p4_bereit, p4_belegt, p4_oeffnen (entsiegeln und einhängen),
 * p4_aushaengen, p4_rechte_... und die Meldungen (sony_antwort, technik, sony_log). */
static bool p4_konto_ok(const char *k) { return k && strlen(k) == 8 && strspn(k, "0123456789abcdef") == 8; }
#ifdef KERN_LOESCHEN
static int p4_kopiere(const char *von, const char *nach)
{
    int fi = open(von, O_RDONLY | O_NOFOLLOW); if (fi < 0) { technik("open %s: %s", von, strerror(errno)); return -1; }   /* P2-2: keine Verknuepfung folgen */
    int fo = open(nach, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0755); if (fo < 0) { int e = errno; technik("open %s: %s", nach, strerror(e)); close(fi); errno = e; return -1; }
    static char buf[1 << 16]; ssize_t r; int ok = 0, e = 0; const char *was = "";
    while ((r = read(fi, buf, sizeof buf)) > 0) if (write(fo, buf, (size_t)r) != r) { ok = -1; e = errno; was = "write"; break; }
    if (r < 0) { ok = -1; e = errno; was = "read"; }
    if (fsync(fo) != 0 && !ok) { ok = -1; e = errno; was = "fsync"; }
    close(fi); if (close(fo) != 0 && !ok) { ok = -1; e = errno; was = "close"; }
    if (ok) { technik("%s %s -> %s: %s", was, von, nach, strerror(e)); errno = e; }
    return ok;
}
/* ganze Datei lesen (höchstens max), NULL = nicht lesbar */
static unsigned char *p4_lies(const char *p, size_t max, size_t *n)
{
    int fd = open(p, O_RDONLY | O_NOFOLLOW); if (fd < 0) { technik("open %s: %s", p, strerror(errno)); return NULL; }   /* P2-2: keine Verknuepfung folgen */
    struct stat st; memset(&st, 0, sizeof st); if (fstat(fd, &st) != 0 || st.st_size <= 0 || (size_t)st.st_size > max) { technik(SP_EN ? "%s: size %lld" : "%s: Größe %lld", p, (long long)st.st_size); close(fd); return NULL; }
    unsigned char *d = malloc((size_t)st.st_size); size_t g = 0;
    while (d && g < (size_t)st.st_size) { ssize_t r = read(fd, d + g, (size_t)st.st_size - g); if (r <= 0) break; g += (size_t)r; }
    close(fd);
    if (!d || g != (size_t)st.st_size) { technik(SP_EN ? "%s: only %zu of %lld bytes readable (%s)" : "%s: nur %zu von %lld Byte lesbar (%s)", p, g, (long long)st.st_size, strerror(errno)); free(d); return NULL; }
    *n = g; return d;
}
/* Prüfung 809 P3-2: ließ sich ein Abbild nicht wieder schließen, wird nie ein weiteres darüber eingehängt - vorher noch einmal schließen, sonst bleibt alles, wie es ist */
static bool p4_haengt;
static bool p4_schliessen(void) { p4_haengt = !p4_aushaengen(); return !p4_haengt; }
/* Kopie von <ordner>/trophy.img (+ sealedkey) nach P4_ARBEIT/<name>.img einhängen; true = eingehängt unter P4_MP */
static bool p4_einhaengen(const char *ordner, const char *name, char *grund, size_t gl)
{
    char q[300], z[300], kz[300]; struct stat ks; p4_kaputt = 0;
    if (p4_haengt && !p4_schliessen()) { snprintf(grund, gl, "%s", SA("ein Trophäen-Abbild ließ sich nicht wieder schließen", "a trophy image could not be closed again")); return false; }
    mkdir(P4_ARBEIT, 0777);
    snprintf(q, sizeof q, "%s/trophy.img", ordner); snprintf(z, sizeof z, P4_ARBEIT "/%s.img", name);
    if (p4_kopiere(q, z) != 0) { snprintf(grund, gl, SA("Kopie von %s nicht möglich (%s)", "copy of %s not possible (%s)"), q, strerror(errno)); return false; }
    snprintf(q, sizeof q, "%s/sealedkey", ordner); snprintf(kz, sizeof kz, P4_ARBEIT "/%s.key", name);
    if (lstat(q, &ks) != 0 && errno == ENOENT) p4_kaputt = 2;   /* ohne Schlüssel lässt es sich nie öffnen */
    if (p4_kaputt || p4_kopiere(q, kz) != 0) { snprintf(grund, gl, SA("Kopie von %s nicht möglich (%s)", "copy of %s not possible (%s)"), q, strerror(errno)); return false; }
    /* Aufbau aller acht Paare von drei Konsolen (13.60, 14.42): sealedkey hat 0x60 Byte und beginnt mit "pfsSKKey", trophy.img mit 1 und 0x01332A0B (PFS) */
    unsigned char sk[0x60], kopf[16]; int fd = open(kz, O_RDONLY | O_NOFOLLOW); const ssize_t kn = fd >= 0 ? read(fd, sk, sizeof sk) : -1; if (fd >= 0) close(fd);
    fd = open(z, O_RDONLY | O_NOFOLLOW); const ssize_t bn = fd >= 0 ? read(fd, kopf, sizeof kopf) : -1; if (fd >= 0) close(fd);
    if (kn < 0 || bn < 0) { snprintf(grund, gl, SA("Kopie von %s nicht lesbar (%s)", "copy of %s not readable (%s)"), ordner, strerror(errno)); return false; }
    if (kn < (ssize_t)sizeof sk || bn < (ssize_t)sizeof kopf) p4_kaputt = 2;
    else if (memcmp(sk, "pfsSKKey", 8) != 0 || memcmp(kopf, "\1\0\0\0\0\0\0\0\x0b\x2a\x33\x01", 12) != 0) p4_kaputt = 1;
    if (p4_kaputt) { snprintf(grund, gl, "%s", SA("Trophäen-Abbild oder Schlüssel beschädigt", "trophy image or key damaged")); return false; }   /* so etwas der PS5 gar nicht erst geben */
    return p4_oeffnen(z, sk, grund, gl);
}
static void p4_aufraeumen(void)
{
    static const char *const n[4] = { P4_ARBEIT "/spiel.img", P4_ARBEIT "/spiel.key", P4_ARBEIT "/liste.img", P4_ARBEIT "/liste.key" };
    if (p4_haengt && !p4_schliessen()) return;   /* die Kopie ist noch eingehängt - beim nächsten Mal */
    for (int i = 0; i < 4; i++) unlink(n[i]);
    rmdir(P4_ARBEIT);
}
/* Datei neben dem Original schreiben, Besitzer und Rechte übernehmen; 0 = bereit unter <orig>.ps5c (dann umbenennen), -1 = nein */
static int p4_daneben(const char *orig, const char *tmp, const void *inhalt, size_t n)
{
    struct stat ost;
    if (stat(orig, &ost) != 0) { technik("stat %s: %s", orig, strerror(errno)); return -1; }
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) { technik("open %s: %s", tmp, strerror(errno)); return -1; }
    bool ok = write(fd, inhalt, n) == (ssize_t)n && fsync(fd) == 0;
    if (!ok) technik("write %s: %s", tmp, strerror(errno));
    if (close(fd) != 0) ok = false;
    if (!ok || chown(tmp, ost.st_uid, ost.st_gid) != 0 || chmod(tmp, ost.st_mode & 07777) != 0) { if (ok) technik("chown/chmod %s: %s", tmp, strerror(errno)); unlink(tmp); return -1; }
    return 0;
}
/* NEU 2.1: Zusammenfassung lesen; 1 = gelesen, -1 = nicht da oder anderer Aufbau (dann steht im Protokoll, ob es sie gibt und wie sie anfängt - nur der Aufbau,
 * jede Zahl wird zu einem #, auch ihre Länge steht nicht da) */
static int p4_zusammenfassung(const char *pfad, int sw[4])
{
    size_t sn = 0; unsigned char *sd = p4_lies(pfad, 4096, &sn);
    int sok = sd ? kern_trpsummary_werte(sd, sn, sw) : -1;
    if (sd && sok != 1) { char b[100]; size_t i = 0; for (size_t q = 0; q < sn && i < sizeof b - 1; q++) { const bool zi = sd[q] >= '0' && sd[q] <= '9'; if (zi && i && b[i - 1] == '#') continue; b[i++] = zi ? '#' : sd[q] >= 32 && sd[q] < 127 ? (char)sd[q] : '.'; } b[i] = 0; technik(SP_EN ? "trpsummary.dat, %zu bytes: %s" : "trpsummary.dat, %zu Byte: %s", sn, b); }
    free(sd);
    return sok;
}
/* NEU 2.1 (#3431, #3590/#3591, #3647): einmal je Konto und Start die ganze Lage der Spiele-Liste ins Protokoll - auch wenn alles stimmt. So zeigt schon die
 * erste Meldung, welcher Zähler abweicht und warum, ohne eine einzige Trophäen-Zahl */
static void p4_lage(arena *a, const char *konto, const char *liste, const unsigned char *d, size_t n)
{
    static char gesehen[16][9]; static int gn = 0;
    for (int i = 0; i < gn; i++) if (!strcmp(gesehen[i], konto)) return;
    if (gn < 16) snprintf(gesehen[gn++], 9, "%s", konto);
    char p[160]; snprintf(p, sizeof p, "%s/trpsummary.dat", liste); int sw[4] = { 0, 0, 0, 0 }; char vorher[sizeof g_technik]; memcpy(vorher, g_technik, sizeof vorher);
    int sok = p4_zusammenfassung(p, sw); char dazu[sizeof g_technik]; snprintf(dazu, sizeof dazu, "%s", g_technik + strlen(vorher)); memcpy(g_technik, vorher, sizeof vorher);
    bool gut = false; const char *t = kern_trpuser_lage(a, d, n, sok == 1 ? sw : NULL, &gut);
    sony_log(gut ? (SP_EN ? "PS4 trophies: Sony's game list of account %s is as known (%s)%s%s" : "PS4-Trophäen: Sonys Spiele-Liste von Konto %s ist wie bekannt (%s)%s%s")
                 : (SP_EN ? "PS4 trophies: Sony's game list of account %s differs from what we know: %s%s%s" : "PS4-Trophäen: Sonys Spiele-Liste von Konto %s weicht vom Bekannten ab: %s%s%s"), konto, t, dazu[0] ? " - " : "", dazu);
}
#include "ps4tr_ersetzen.h"
/* NEU 2.1 (Prüfungen 802 und 803): die fertige Liste (P4_ARBEIT/liste.img) und die neue Zusammenfassung einsetzen, beide oder keine. Erst wird alles daneben
 * vorbereitet (auch die alte Zusammenfassung zum Zurücknehmen), dann in je einem Schritt ersetzt (rename). nw NULL = Zusammenfassung bleibt. code 200 = fertig */
static antwort p4_beide_ersetzen(arena *a, const char *liste, const char *spfad, const int *nw)
{
    char orig[160], l_neu[170], s_neu[170], s_alt[170]; struct stat ost; antwort r; int e = 1; bool fehlt = false;
    snprintf(orig, sizeof orig, "%s/trophy.img", liste); snprintf(l_neu, sizeof l_neu, "%s/trophy.img.ps5c", liste);
    snprintf(s_neu, sizeof s_neu, "%s/trpsummary.dat.ps5c", liste); snprintf(s_alt, sizeof s_alt, "%s/trpsummary.dat.ps5c_alt", liste);
    if (nw) {
        char txt[200]; const int l = kern_trpsummary_text(nw, txt, sizeof txt);
        size_t an = 0; unsigned char *alt = l < 0 ? NULL : p4_lies(spfad, 4096, &an);
        /* F-113: gibt es noch keine Zusammenfassung, entsteht sie neu - geht die Liste danach nicht, kommt sie wieder weg */
        struct stat zst; fehlt = l >= 0 && !alt && (lstat(spfad, &zst) != 0 ? errno == ENOENT : zst.st_size == 0);   /* eine leere Datei zählt wie keine (Prüfung 807 P3-5) */
        const bool ok = fehlt ? p4_daneben(orig, s_neu, txt, (size_t)l) == 0 && chmod(s_neu, 0770) == 0
                              : alt && p4_daneben(spfad, s_neu, txt, (size_t)l) == 0 && p4_daneben(spfad, s_alt, alt, an) == 0;
        free(alt);
        if (!ok) { if (l >= 0) { unlink(s_neu); unlink(s_alt); } return sony_antwort(a, 550, SA("550 neue Zusammenfassung ließ sich nicht vorbereiten - nichts geändert", "550 the new summary could not be prepared - nothing changed")); }
    }
    if (stat(orig, &ost) != 0 || p4_kopiere(P4_ARBEIT "/liste.img", l_neu) != 0) {
        technik("%s: %s", orig, strerror(errno));
        r = sony_antwort(a, 550, SA("550 geänderte Liste ließ sich nicht neben das Original legen - nichts geändert", "550 the changed list could not be placed next to the original - nothing changed"));
    } else {
        e = chown(l_neu, ost.st_uid, ost.st_gid) != 0 || chmod(l_neu, ost.st_mode & 07777) != 0 ? 1 : ps4tr_ersetzen(l_neu, orig, nw ? s_neu : NULL, spfad, fehlt ? NULL : s_alt);
        if (e) technik("chown/chmod/rename %s: %s (%d)", l_neu, strerror(errno), e);
        if (e == 2) sony_log("%s", SA("PS4-Trophäen: trpsummary.dat ist schon neu, trophy.img noch alt. Die bisherige Zusammenfassung liegt daneben als trpsummary.dat.ps5c_alt - bitte das Protokoll schicken",
                                      "PS4 trophies: trpsummary.dat is already new, trophy.img still old. The previous summary is next to it as trpsummary.dat.ps5c_alt - please send the log"));   /* Prüfung 804 P3-1 */
        r = e == 0 ? sony_antwort(a, 200, "200 OK")
          : e == 1 ? sony_antwort(a, 550, SA("550 Original ließ sich nicht ersetzen - nichts geändert", "550 the original could not be replaced - nothing changed"))
                   : sony_antwort(a, 550, SA("550 Liste ließ sich nicht ersetzen und die alte Zusammenfassung nicht zurücklegen", "550 the list could not be replaced and the old summary could not be put back"));
    }
    unlink(l_neu); if (nw) { unlink(s_neu); if (e != 2) unlink(s_alt); }   /* eigene Hilfsdateien; ließ sich die alte Zusammenfassung nicht zurücklegen, bleibt ihre Kopie liegen */
    return r;
}
/* NEU 2.1 (F-100/F-116): Sonys Spiele-Liste eines Kontos lesen und merken, solange trophy.img dieselbe Datei mit demselben Stand ist - Nachschauen, Sichern und
 * der Vergleich beim Zurückholen fragen mehrmals, und jedes Mal wurden 8 MB kopiert und eingehängt. 1 = gelesen (*d, *n), 0 = es gibt keine Liste oder die der
 * PS5 ist noch leer, -1 = nicht lesbar (grund), -2 = gelesen, aber das Abbild ließ sich nicht gleich wieder schließen (Prüfung 813: kein Zeichen für eine kaputte Liste) */
static int p4_liste_holen(arena *a, const char *konto, const unsigned char **d, size_t *n, char *grund, size_t gl)
{
    static struct { char konto[9]; struct stat st; unsigned char *d; size_t n; bool leer; } M[8]; static int naechster = 0;
    char liste[120], img[140]; struct stat st, t; *d = NULL; *n = 0; p4_kaputt = 0;
    snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto); snprintf(img, sizeof img, "%s/trophy.img", liste);
    if (lstat(img, &st) != 0) { if (errno == ENOENT) return 0; snprintf(grund, gl, "%s: %s", img, strerror(errno)); return -1; }
    int i = 0; while (i < 8 && strcmp(M[i].konto, konto)) i++;
    if (i < 8 && (M[i].d || M[i].leer) && st.st_ino == M[i].st.st_ino && st.st_size == M[i].st.st_size && st.st_mtim.tv_sec == M[i].st.st_mtim.tv_sec && st.st_mtim.tv_nsec == M[i].st.st_mtim.tv_nsec
        && st.st_ctim.tv_sec == M[i].st.st_ctim.tv_sec && st.st_ctim.tv_nsec == M[i].st.st_ctim.tv_nsec) { *d = M[i].d; *n = M[i].n; return M[i].leer ? 0 : 1; }
    if (i == 8) { i = naechster; naechster = (naechster + 1) % 8; }
    free(M[i].d); memset(&M[i], 0, sizeof M[i]);
    if (!p4_einhaengen(liste, "liste", grund, gl)) return -1;
    const bool leer = stat(P4_MP "/TRPUSER.DAT", &t) != 0 ? errno == ENOENT : t.st_size == 0;
    size_t m = 0; unsigned char *x = leer ? NULL : p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &m);
    if (!p4_schliessen()) { free(x); snprintf(grund, gl, "%s", SA("Liste der PS4-Spiele ließ sich nicht wieder schließen", "list of PS4 games could not be closed again")); return -2; }
    if (!leer && !x) { snprintf(grund, gl, "%s", SA("Liste der PS4-Spiele nicht lesbar", "list of PS4 games not readable")); return -1; }
    if (x) p4_lage(a, konto, liste, x, m);
    snprintf(M[i].konto, sizeof M[i].konto, "%s", konto); M[i].st = st; M[i].d = x; M[i].n = m; M[i].leer = leer; *d = x; *n = m;
    return leer ? 0 : 1;
}
static antwort p4_eintrag_holen(arena *a, const char *konto, const char *npwr)
{
    char grund[300] = ""; const unsigned char *d = NULL; size_t n = 0; const char *g = NULL; unsigned char e[TRPUSER_EINTRAG];
    const int l = p4_liste_holen(a, konto, &d, &n, grund, sizeof grund);
    if (l < 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    const int r = l ? kern_trpuser_eintrag(d, n, npwr, e, sizeof e, &g) : 0;
    if (r < 0) return sony_antwort(a, 550, a_fmt(a, "550 %s", g ? g : SA("Liste der PS4-Spiele nicht lesbar", "list of PS4 games not readable")));
    if (r == 0) return sony_antwort(a, 200, "200 -");
    char h[2 * sizeof e + 8]; int w = snprintf(h, sizeof h, "200 ");
    for (size_t i = 0; i < sizeof e; i++) w += snprintf(h + w, sizeof h - (size_t)w, "%02x", e[i]);
    return sony_antwort(a, 200, a_fmt(a, "%s", h));
}
/* 1.9 und 2.0 ersetzten einen leeren Gesamtzähler der PS5 durch den gesicherten (legten ihn dafür als .ps5c_leer beiseite). 2.1 tut das nicht mehr (F-116) und
 * räumt nur noch auf, was dabei liegen geblieben sein kann. */
/* Prüfung 728 (P3): ein abgebrochenes Ersetzen des leeren Gesamtzählers zurücknehmen. Merker P4_ARBEIT/ersetzt_<Konto> = welche Dateien der
 * PS5 vorher da waren (Bits wie n3). Mit Merker: beiseite Gelegtes zurück, eigene halb eingesetzte Dateien weg, noch nicht Bewegtes bleibt.
 * Ohne Merker war das Ersetzen fertig (der Merker geht zuerst weg) - dann nur übrig gebliebene .ps5c_leer weg. */
static bool p4_leer_aufraeumen(const char *konto)   /* Prüfung 729 P2-1: false = Reste stehen gelassen - dann nichts ersetzen */
{
    static const char *const n3[3] = { "trpsummary.dat", "sealedkey", "trophy.img" };
    char liste[120], m[200], p[3][200], z2[3][220]; struct stat st, ms;
    snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto); snprintf(m, sizeof m, P4_ARBEIT "/ersetzt_%s", konto);
    int maske = -1;
    { int fd = open(m, O_RDONLY | O_NOFOLLOW); if (fd >= 0) { char b[8] = ""; if (fstat(fd, &ms) == 0 && read(fd, b, sizeof b - 1) > 0) maske = atoi(b) & 7; close(fd); } }
    bool alles = true, alt[3], da[3], fremd = false;
    for (int i = 0; i < 3; i++) {
        snprintf(p[i], sizeof p[i], "%s/%s", liste, n3[i]); snprintf(z2[i], sizeof z2[i], "%s.ps5c_leer", p[i]);
        alt[i] = lstat(z2[i], &st) == 0;
        da[i] = lstat(p[i], &st) == 0;
        /* Prüfung 729 P2-1: eigen ist nur eine gewöhnliche Datei, angelegt und zuletzt geändert in den 30 Sekunden nach dem Merker */
        if (maske >= 0 && da[i] && (alt[i] || !(maske & (1 << i))))
            if (!(S_ISREG(st.st_mode) && st.st_ctime >= ms.st_mtime - 2 && st.st_ctime <= ms.st_mtime + 30 && st.st_mtime <= ms.st_mtime + 30)) fremd = true;
    }
    if (maske < 0) {   /* ohne Merker war das Ersetzen fertig - nur ein übrig gebliebenes .ps5c_leer weg (zurück, wenn am Platz nichts liegt) */
        for (int i = 0; i < 3; i++) {
            if (!alt[i]) continue;
            if (da[i]) unlink(z2[i]);
            else if (rename(z2[i], p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be put back" : "PS4-Trophäen: %s ließ sich nicht zurücklegen", z2[i]); }
        }
        return alles;
    }
    if (fremd) {   /* Prüfung 730 P2-1/P3-2: für den Gesamtzähler als Ganzes entscheiden - liegt am Platz auch nur eine Datei, die die PS5 nach dem
                    * Abbruch angelegt oder weitergeführt hat, bleibt der Platz ganz unangetastet (nie Schlüssel und Abbild mischen). Beiseite liegt
                    * dann nur der vorher geprüft leere alte Gesamtzähler - der kommt weg, sonst bliebe das Zurückholen für dieses Konto gesperrt */
        for (int i = 0; i < 3; i++) if (alt[i] && unlink(z2[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be removed" : "PS4-Trophäen: %s ließ sich nicht entfernen", z2[i]); }
        if (alles) unlink(m);
        if (alles) sony_log(SP_EN ? "PS4 trophies: after an interrupted replacement the PS5 has created its own trophy totals (%s) - they stay as they are, the leftovers were cleaned up"
                                  : "PS4-Trophäen: nach einem abgebrochenen Ersetzen hat die PS5 selbst einen Gesamtzähler (%s) angelegt - der bleibt, die Reste wurden aufgeräumt", konto);   /* Prüfung 731 P3-3: nur, wenn es stimmt */
        return alles;
    }
    for (int i = 0; i < 3; i++) {   /* alles am Platz stammt vom abgebrochenen Ersetzen (oder ist das noch nicht bewegte Original): zurücknehmen */
        if (!alt[i]) {
            if (da[i] && !(maske & (1 << i)) && unlink(p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be removed" : "PS4-Trophäen: %s ließ sich nicht entfernen", p[i]); }
            continue;
        }
        if (da[i] && unlink(p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be removed" : "PS4-Trophäen: %s ließ sich nicht entfernen", p[i]); continue; }
        if (rename(z2[i], p[i]) != 0) { alles = false; sony_log(SP_EN ? "PS4 trophies: %s could not be put back" : "PS4-Trophäen: %s ließ sich nicht zurücklegen", z2[i]); }
    }
    if (alles) { unlink(m); sony_log(SP_EN ? "PS4 trophies: an interrupted replacement of the trophy totals (%s) was undone" : "PS4-Trophäen: abgebrochenes Ersetzen des Gesamtzählers (%s) zurückgenommen", konto); }
    else sony_log(SP_EN ? "PS4 trophies: an interrupted replacement of the trophy totals (%s) could not be fully undone - the leftovers stay, nothing is replaced; please send the log"
                        : "PS4-Trophäen: abgebrochenes Ersetzen des Gesamtzählers (%s) nicht ganz zurückgenommen - die Reste bleiben, es wird nichts ersetzt; bitte das Protokoll schicken", konto);
    return alles;
}
#endif
/* ---- NEU 2.1 (F-116; da_Chris86 1.1.2027 16:05: "mir geht es um eine langfristige Lösung, dass wir dieses Problem jetzt endlich mal in den Griff bekommen
 * und eliminieren"): DIE Stelle, an der Sonys Liste der PS4-Spiele geändert wird. Bis 2.0 gab es dafür drei Wege (Austragen beim Löschen, Eintragen und
 * "Gesamtzähler einsetzen" beim Zurückholen), jeder mit eigenen Sonderfällen: letztes Spiel, leerer Zähler, fehlender Zähler, alte Sicherung, fehlender
 * Eintrag. Jetzt gilt eine Regel: in der Liste stehen genau die Spiele, deren Trophäen auf der PS5 liegen, und jeder Eintrag kommt aus den Trophäen selbst
 * (kern_trpuser_abgleich, kern_trpuser_eintrag_aus). Trophäen werden hier nie geändert. */
#ifdef KERN_LOESCHEN
/* ganze TRPTITLE.DAT und TRPTRANS.DAT eines PS4-Spiels (der Aufrufer gibt beide frei). 0 = gelesen, -1 = nicht lesbar (grund), -2 = das Abbild ließ sich nicht
 * wieder schließen */
static int p4_titel_lesen(const char *ordner, unsigned char **titel, size_t *tn, unsigned char **trans, size_t *rn, char *grund, size_t gl)
{
    *titel = *trans = NULL; *tn = *rn = 0;
    if (!p4_einhaengen(ordner, "spiel", grund, gl)) return -1;
    size_t n = 0, m = 0; unsigned char *d = p4_lies(P4_MP "/TRPTITLE.DAT", 1 << 20, &n), *r = d ? p4_lies(P4_MP "/TRPTRANS.DAT", 1 << 20, &m) : NULL;
    if (!d || !r) snprintf(grund, gl, "%s", d ? "TRPTRANS.DAT" : "TRPTITLE.DAT");
    const bool zu = p4_schliessen();
    if (!zu || !d || !r) { free(d); free(r); return zu ? -1 : -2; }
    *titel = d; *tn = n; *trans = r; *rn = m;
    return 0;
}
/* Eintrag eines Spiels, wie er in Sonys Liste stehen muss; NULL = nicht lesbar (steht dann in technik), *fest: das Abbild ließ sich nicht wieder schließen.
 * titel/tn (dürfen NULL sein) bekommen TRPTITLE.DAT */
static unsigned char *p4_eintrag_bauen(arena *a, const char *konto, const char *npwr, unsigned char **titel, size_t *tn, bool *fest)
{
    char grund[300] = ""; unsigned char *t = NULL, *r = NULL; size_t m = 0, l = 0; const char *g = NULL; *fest = false;
    const int e = p4_titel_lesen(a_fmt(a, "/user/home/%s/trophy/data/%s", konto, npwr), &t, &m, &r, &l, grund, sizeof grund);
    if (e == -2) { *fest = true; return NULL; }
    unsigned char *x = a_hole(a, TRPUSER_EINTRAG);
    const bool ok = e == 0 && kern_trpuser_eintrag_aus(t, m, r, l, x, NULL, &g) == 0 && !strcmp((const char *)x + 0x10, npwr);
    if (!ok) technik("%s: %s", npwr, e ? grund : g ? g : SA("nennt ein anderes Spiel", "names another game"));
    free(r);
    if (ok && titel && !*titel) { *titel = t; *tn = m; } else free(t);
    return ok ? x : NULL;
}
/* es gibt noch keinen Gesamtzähler (oder sein Abbild lässt sich nicht öffnen): alle drei Dateien anlegen. Das Abbild liegt fertig in P4_ARBEIT, sein Schlüssel
 * ist der des Spiels, aus dessen Abbild es entstand. Erst alles daneben, dann je ein rename; war vorher keiner da und geht etwas schief, kommt Neues wieder weg */
static antwort p4_drei_anlegen(arena *a, const char *konto, const char *liste, const char *behaelter, const int nw[4], bool gab_es)
{
    static const struct { const char *name; mode_t m; } F[3] = { { "trpsummary.dat", 0770 }, { "sealedkey", 0770 }, { "trophy.img", 0700 } };   /* Rechte wie von der PS5 (.44, 1.1.2027) */
    char eltern[120], q[200], z[3][200], zn[3][210], txt[200]; struct stat est; bool ordner_neu = false, ok = true; int gesetzt = 0;
    snprintf(eltern, sizeof eltern, "/user/home/%s/trophy/data", konto);
    for (int i = 0; i < 3; i++) { snprintf(z[i], sizeof z[i], "%s/%s", liste, F[i].name); snprintf(zn[i], sizeof zn[i], "%s.ps5c", z[i]); }
    if (stat(eltern, &est) != 0 || !S_ISDIR(est.st_mode)) { technik("%s: %s", eltern, strerror(errno)); return sony_antwort(a, 550, SA("550 Trophäen-Ordner des Kontos fehlt - nichts geändert", "550 the account's trophy folder is missing - nothing changed")); }
    if (mkdir(liste, 0770) == 0) { ordner_neu = true; ok = chown(liste, est.st_uid, est.st_gid) == 0 && chmod(liste, 0770) == 0; }
    else if (errno != EEXIST) ok = false;
    if (!ok) technik("mkdir %s: %s", liste, strerror(errno));
    const int tl = kern_trpsummary_text(nw, txt, sizeof txt);
    for (int i = 0; i < 3 && ok; i++) {
        if (i == 0) {
            int fd = open(zn[i], O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
            ok = tl > 0 && fd >= 0 && write(fd, txt, (size_t)tl) == tl && fsync(fd) == 0;
            if (fd >= 0 && close(fd) != 0) ok = false;
        } else { snprintf(q, sizeof q, "%s/sealedkey", behaelter); ok = p4_kopiere(i == 1 ? q : P4_ARBEIT "/liste.img", zn[i]) == 0; }
        if (ok) ok = chown(zn[i], est.st_uid, est.st_gid) == 0 && chmod(zn[i], F[i].m) == 0;
        if (!ok) technik("%s: %s", zn[i], strerror(errno));
    }
    for (int i = 0; i < 3 && ok; i++) { ok = rename(zn[i], z[i]) == 0; if (ok) gesetzt |= 1 << i; else technik("rename %s: %s", zn[i], strerror(errno)); }
    if (ok) return sony_antwort(a, 200, "200 OK");
    for (int i = 0; i < 3; i++) { unlink(zn[i]); if (!gab_es && (gesetzt & 1 << i)) unlink(z[i]); }
    if (ordner_neu) rmdir(liste);
    if (gab_es && gesetzt) return sony_antwort(a, 550, SA("550 der unlesbare Gesamtzähler ließ sich nicht ganz ersetzen - bitte noch einmal versuchen", "550 the unreadable trophy totals could not be fully replaced - please try again"));
    return sony_antwort(a, 550, SA("550 Gesamtzähler ließ sich nicht anlegen - nichts geändert", "550 the trophy totals could not be created - nothing changed"));
}
/* ganz = die ganze Liste aus den Trophäen neu schreiben (Reparieren); sonst nur die genannten Spiele. "200 <geändert> <offen>[ NPWR,...]", 550 = nichts geändert */
/* Ist die Liste wirklich kaputt, oder kann Cleanup gerade gar kein Abbild öffnen (Rechte, Dienst der PS5)? Sicher ist es, wenn Schlüssel oder Abbild fehlen
 * bzw. zu kurz sind, sonst nur, wenn sich daneben ein anderes öffnen lässt - die PS5 legt für jedes Konto eines an (Prüfung 808 P3-1) */
static bool p4_gegenprobe(arena *a, const char *konto, int kaputt)
{
    if (kaputt != 1) return kaputt == 2;
    DIR *h = opendir("/user/home"); struct dirent *e, *f; bool auf = false; int versuche = 0; if (!h) return false;
    while (!auf && versuche < 8 && (e = readdir(h)) != NULL) {
        if (!p4_konto_ok(e->d_name)) continue;
        const char *o = a_fmt(a, "/user/home/%s/trophy/data", e->d_name); DIR *v = opendir(o); if (!v) continue;
        while (!auf && versuche < 8 && (f = readdir(v)) != NULL) {
            struct stat st; char g[300]; const char *x = a_fmt(a, "%s/%s", o, f->d_name);
            if (f->d_name[0] == '.' || (!strcmp(e->d_name, konto) && !strcmp(f->d_name, "sce_trop")) || stat(a_fmt(a, "%s/trophy.img", x), &st) != 0 || p4_belegt(e->d_name) != 0) continue;
            versuche++; auf = p4_einhaengen(x, "spiel", g, sizeof g) && p4_schliessen();
            if (p4_haengt) versuche = 8;   /* nicht weitersuchen (Prüfung 809 P3-2) */
        }
        closedir(v);
    }
    closedir(h);
    if (!auf) technik("%s", SA("kein anderes Trophäen-Abbild ließ sich öffnen - ob die Liste kaputt ist, bleibt offen", "no other trophy image could be opened - whether the list is damaged stays open"));
    return auf;
}
/* Sonys Liste ist kaputt, und PS4-Trophäen liegen (nach diesem Löschen) keine mehr da: sie geht ganz weg. Dann lädt die Übersicht, und mit den nächsten
 * PS4-Trophäen legen die PS5 oder Cleanup sie neu an (Befund 15.12.2026: B und T3). Bis 2.0 ging das über "alles zusammen löschen" */
static antwort p4_liste_weg(arena *a, const char *konto, const char *liste, int bn)
{
    static const char *const n3[3] = { "trophy.img", "sealedkey", "trpsummary.dat" }; char p[200]; const char *rest = "";
    if (p4_belegt(konto) != 0) return sony_antwort(a, 550, SA("550 der Gesamtzähler der PS5 hat sich gerade verändert oder ist geöffnet - nichts geändert", "550 the PS5's trophy totals just changed or are open - nothing changed"));
    for (int i = 0; i < 3; i++) {
        snprintf(p, sizeof p, "%s/%s", liste, n3[i]);
        if (unlink(p) == 0 || errno == ENOENT) continue;
        technik("unlink %s: %s", p, strerror(errno));   /* ohne das Abbild (i = 0) gibt es keine Liste mehr; was danach liegen bleibt, nennt das Protokoll (Prüfungen 808 P3-3, 809 P3-1) */
        rest = a_fmt(a, SP_EN ? "%s; could not be removed: %s (%s)" : "%s; ließ sich nicht entfernen: %s (%s)", rest, n3[i], strerror(errno));
        if (i == 0) return sony_antwort(a, 550, SA("550 die unlesbare Liste der PS4-Spiele ließ sich nicht entfernen", "550 the unreadable list of PS4 games could not be removed"));
    }
    if (rmdir(liste) != 0) technik("rmdir %s: %s", liste, strerror(errno));   /* ein leerer Ordner stört nicht */
    sony_log(SP_EN ? "PS4 trophies: the list of PS4 games (%s) was not readable and no PS4 trophies remain - removed%s" : "PS4-Trophäen: Liste der PS4-Spiele (%s) war nicht lesbar, und PS4-Trophäen bleiben keine - entfernt%s", konto, rest);
    return sony_antwort(a, 200, a_fmt(a, "200 %d 0", bn > 0 ? bn : 1));
}
static antwort p4_abgleich_innen(arena *a, const char *konto, bool ganz, ps4tr_spiel *sp, int bn, bool *zu)   /* zu: ihr Abbild ist kaputt - dann geht es nur über alle Trophäen (ganz) */
{
    char grund[300] = "", liste[120], spfad[160], img[160]; struct stat bst, st; memset(&bst, 0, sizeof bst);
    snprintf(liste, sizeof liste, "/user/home/%s/trophy/data/sce_trop", konto); snprintf(spfad, sizeof spfad, "%s/trpsummary.dat", liste); snprintf(img, sizeof img, "%s/trophy.img", liste);
    if (!p4_leer_aufraeumen(konto))   /* Reste eines in 1.9/2.0 abgebrochenen Einsetzens (Prüfungen 727 bis 731) */
        return sony_antwort(a, 550, SA("550 Reste eines abgebrochenen Einsetzens des Gesamtzählers liegen noch da - nichts geändert, bitte das Protokoll schicken", "550 leftovers of an interrupted replacement of the trophy totals are still there - nothing changed, please send the log"));
    /* 1. der Eintrag jedes Spiels, dessen Trophäen da sind - aus den Trophäen */
    unsigned char *titel = NULL; size_t tn = 0; const char *erstes = NULL; int ist = 0;
    for (int i = 0; i < bn; i++) {
        sp[i].eintrag = NULL; sp[i].drin = false;
        if (!sp[i].da) continue;
        ist++;
        bool fest = false; const bool hat = titel != NULL;
        sp[i].eintrag = p4_eintrag_bauen(a, konto, sp[i].npwr, &titel, &tn, &fest);
        if (fest) { free(titel); return sony_antwort(a, 550, SA("550 Fortschritt des Spiels ließ sich nicht wieder schließen - nichts geändert", "550 the game's progress could not be closed again - nothing changed")); }
        if (titel && !hat) erstes = a_fmt(a, "/user/home/%s/trophy/data/%s", konto, sp[i].npwr);
    }
    /* 2. Sonys Liste öffnen: eine Kopie ihres Abbilds. Gibt es sie nicht, wird das Abbild des ersten lesbaren Spiels ihr Behälter */
    bool gab_es = lstat(img, &bst) == 0;
    if (!gab_es && errno != ENOENT) { technik("%s: %s", img, strerror(errno)); free(titel); return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele nicht lesbar - nichts geändert", "550 list of PS4 games not readable - nothing changed")); }
    if (!gab_es && !ist) return sony_antwort(a, 200, "200 0 0");   /* keine Liste, keine Trophäen */
    const char *behaelter = gab_es ? liste : erstes; bool offen = false;
    if (gab_es) {
        offen = p4_einhaengen(liste, "liste", grund, sizeof grund); const int kaputt = p4_kaputt;
        if (!offen && ganz && erstes) { technik("%s", grund); behaelter = erstes; }   /* Reparieren: ihr Abbild ist kaputt */
        else if (!offen && ganz && !ist && p4_gegenprobe(a, konto, p4_kaputt)) { technik("%s", grund); return p4_liste_weg(a, konto, liste, bn); }   /* (titel ist hier NULL: kein Spiel gelesen) */
        else if (!offen) { *zu = kaputt && !ganz; free(titel); return sony_antwort(a, 550, a_fmt(a, "550 %s", grund)); }
    }
    if (!behaelter) return sony_antwort(a, 550, SA("550 von keinem der PS4-Spiele ist der Fortschritt lesbar - nichts geändert", "550 none of the PS4 games has readable progress - nothing changed"));
    size_t n = 0; unsigned char *d = NULL;
    if (offen && stat(P4_MP "/TRPUSER.DAT", &st) == 0 && st.st_size > 0) {   /* fehlt die Datei oder ist sie leer: die PS5 hat ihn nach dem Löschen selbst angelegt - eine Liste ohne Spiele */
        d = p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n);
        if (!d && !ganz) { p4_schliessen(); free(titel); return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele nicht lesbar - nichts geändert", "550 list of PS4 games not readable - nothing changed")); }
        if (d) p4_lage(a, konto, liste, d, n);
    }
    if (!offen && !p4_einhaengen(behaelter, "liste", grund, sizeof grund)) { free(titel); return sony_antwort(a, 550, a_fmt(a, "550 %s", grund)); }
    /* 3. was geschrieben werden muss (kern_ps4tr.c) */
    int sw[4] = { 0, 0, 0, 0 }; const int sok = p4_zusammenfassung(spfad, sw); const bool keine = sok != 1 && (lstat(spfad, &st) != 0 ? errno == ENOENT : st.st_size == 0);   /* leer zählt wie keine */
    ps4tr_neu e; kern_ps4tr_rechnen(d, n, titel, tn, sp, bn, ganz, sok, keine, sw, &e); const char *g = e.grund;
    int fehlen = 0; const char *fn = ""; for (int i = 0; i < bn; i++) if (sp[i].da && !sp[i].drin) { fehlen++; fn = a_fmt(a, "%s%s%s", fn, fn[0] ? "," : "", sp[i].npwr); }
    const char *fertig = a_fmt(a, "200 %d %d%s%s", e.r, fehlen, fehlen ? " " : "", fn);
    bool ok = e.r >= 0; const bool neue = !d;
    if (ok && e.schreiben) {
        struct stat ws; const bool ws_da = stat(P4_MP, &ws) == 0;
        if (behaelter == erstes) { unlink(P4_MP "/TRPTITLE.DAT"); unlink(P4_MP "/TRPTRANS.DAT"); }   /* mehr ist in einem Spiel-Abbild nicht drin (.44, 1.1.2027) */
        int fd = open(P4_MP "/TRPUSER.DAT", O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0770);
        ok = fd >= 0 && write(fd, e.b, e.n) == (ssize_t)e.n && fsync(fd) == 0;
        if (!ok) technik("write TRPUSER.DAT: %s", strerror(errno));
        if (ok && neue && ws_da && (chown(P4_MP "/TRPUSER.DAT", ws.st_uid, ws.st_gid) != 0 || chmod(P4_MP "/TRPUSER.DAT", 0770) != 0)) technik("chown/chmod TRPUSER.DAT: %s", strerror(errno));
        if (fd >= 0 && close(fd) != 0) ok = false;
        size_t n2 = 0; unsigned char *d2 = ok ? p4_lies(P4_MP "/TRPUSER.DAT", 1 << 20, &n2) : NULL;
        if (ok && (!d2 || n2 != e.n || memcmp(d2, e.b, e.n) != 0)) { technik(SP_EN ? "read back differs (%zu instead of %zu bytes)" : "nachgelesen weicht ab (%zu statt %zu Byte)", n2, e.n); ok = false; }
        free(d2);
        if (!ok) g = SA("geänderte Liste ließ sich nicht sicher schreiben", "the changed list could not be written safely");
    }
    free(e.b); free(d); free(titel);
    if (!p4_schliessen()) return sony_antwort(a, 550, SA("550 Liste der PS4-Spiele ließ sich nicht wieder schließen - nichts geändert", "550 list of PS4 games could not be closed again - nothing changed"));
    if (!ok) return sony_antwort_art(a, 550, a_fmt(a, SA("550 %s - nichts geändert", "550 %s - nothing changed"), g ? g : ""), e.unbekannt ? ANTW_ANDERS : 0);   /* Aufbau unbekannt: bewusst in Ruhe gelassen (E-0101-02) */
    if (!e.schreiben && !e.summe) return sony_antwort(a, 200, fertig);   /* passt schon */
    /* 5. einsetzen - direkt davor noch einmal: nicht geöffnet, und die Liste ist noch die, die oben gelesen wurde (Prüfung 727 P3-4) */
    const bool gleich = gab_es ? lstat(img, &st) == 0 && st.st_ino == bst.st_ino && st.st_size == bst.st_size && st.st_mtim.tv_sec == bst.st_mtim.tv_sec && st.st_mtim.tv_nsec == bst.st_mtim.tv_nsec
                               : lstat(img, &st) != 0 && errno == ENOENT;
    if (p4_belegt(konto) != 0 || !gleich)
        return sony_antwort(a, 550, SA("550 der Gesamtzähler der PS5 hat sich gerade verändert oder ist geöffnet - nichts geändert", "550 the PS5's trophy totals just changed or are open - nothing changed"));
    const antwort w = behaelter == liste ? p4_beide_ersetzen(a, liste, spfad, e.summe ? e.nw : NULL) : p4_drei_anlegen(a, konto, liste, behaelter, e.nw, gab_es);
    if (w.code != 200) return w;
    const char *na = ""; for (int i = 0; i < bn && i < 12; i++) na = a_fmt(a, "%s%s%s", na, na[0] ? ", " : "", sp[i].npwr);   /* ohne Zahlen: Trophäen stehen öffentlich im PSN-Profil */
    sony_log(SP_EN ? "PS4 trophies: list of PS4 games (%s) %s, entries changed: %d (%s%s)" : "PS4-Trophäen: Liste der PS4-Spiele (%s) %s, geänderte Einträge: %d (%s%s)", konto,
             ganz ? SA("aus den Trophäen neu geschrieben", "rewritten from the trophies") : gab_es ? SA("angepasst", "updated") : SA("neu angelegt", "created"), e.r, na, bn > 12 ? ", ..." : "");
    return sony_antwort(a, 200, fertig);
}
/* Fortschritt dieses PS4-Spiels auf der PS5? */
static bool p4_fortschritt_da(const char *konto, const char *npwr) { char p[160]; struct stat st; snprintf(p, sizeof p, "/user/home/%s/trophy/data/%s/trophy.img", konto, npwr); return stat(p, &st) == 0; }
static int p4_alle_spiele(arena *a, const char *konto, ps4tr_spiel **aus)   /* alle PS4-Spiele dieses Kontos mit Fortschritt; -1 = Ordner nicht lesbar */
{
    char o[120]; snprintf(o, sizeof o, "/user/home/%s/trophy/data", konto);
    DIR *v = opendir(o); if (!v) { technik("%s: %s", o, strerror(errno)); return errno == ENOENT ? 0 : -1; }
    int n = 0, platz = 0; ps4tr_spiel *s = NULL; struct dirent *e;
    while ((e = readdir(v)) != NULL) {
        const char *x = e->d_name;
        if (strlen(x) != 12 || strncmp(x, "NPWR", 4) || strspn(x + 4, "0123456789") != 5 || x[9] != '_' || strspn(x + 10, "0123456789") != 2 || !p4_fortschritt_da(konto, x)) continue;
        if (n == platz) { ps4tr_spiel *m = a_hole(a, sizeof *m * (size_t)(platz = platz ? 2 * platz : 32)); if (n) memcpy(m, s, sizeof *m * (size_t)n); s = m; }
        s[n++] = (ps4tr_spiel){ .npwr = a_kopie(a, x), .da = true, .neu = true };
    }
    closedir(v); *aus = s;
    return n;
}
#endif
static antwort ps4tr_abgleich(arena *a, const char *konto, const char *modus, const char *csv)
{
    if (!p4_konto_ok(konto)) return sony_antwort(a, 550, "550 no");
    if (!p4_bereit()) return sony_antwort_art(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"), ANTW_REGEL);
    const int b = p4_belegt(konto);
    if (b > 0) return sony_antwort_art(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"), ANTW_REGEL);
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert", "550 whether the trophies are open could not be checked - nothing changed"));
#ifdef KERN_LOESCHEN
    const bool ganz = !strcmp(modus, "alles"), weg = !strcmp(modus, "weg"); ps4tr_spiel *sp = NULL; int bn = 0;
    if (ganz) { bn = p4_alle_spiele(a, konto, &sp); if (bn < 0) return sony_antwort(a, 550, SA("550 Trophäen-Ordner des Kontos nicht lesbar - nichts geändert", "550 the account's trophy folder is not readable - nothing changed")); }
    else {
        const size_t l = strlen(csv); bn = (int)((l + 1) / 13); sp = a_hole(a, sizeof *sp * (size_t)(bn ? bn : 1));   /* der Aufbau ist geprüft (zugriff_datei.c npwr_liste) */
        for (int i = 0; i < bn; i++) { const char *x = a_kopie_n(a, csv + 13 * i, 12); sp[i] = (ps4tr_spiel){ .npwr = x, .da = !weg && p4_fortschritt_da(konto, x), .neu = true }; }
    }
    p4_rechte alt; p4_rechte_holen(&alt);
    bool zu = false; antwort r = p4_abgleich_innen(a, konto, ganz, sp, bn, &zu);
    if (zu) {   /* Löschen oder Zurückholen, und ihr Abbild ist kaputt (Prüfung 807): sie entsteht neu, aus allen Trophäen, die danach da sein sollen */
        ps4tr_spiel *alle = NULL; const int an = p4_alle_spiele(a, konto, &alle);
        for (int i = 0; i < an; i++) for (int q = 0; q < bn; q++) if (!sp[q].da && !strcmp(alle[i].npwr, sp[q].npwr)) alle[i].da = false;
        if (an >= 0) r = p4_abgleich_innen(a, konto, true, alle, an, &zu);
    }
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    return r;
#else
    (void)modus; (void)csv;
    return sony_antwort(a, 550, SA("550 nicht eingebaut", "550 not built in"));   /* Simulation: nur prüfen */
#endif
}
static antwort ps4tr_pruefen(arena *a, const char *ordner)   /* "SITE PS4TR?" */
{
    if (!ordner) return p4_bereit() ? sony_antwort(a, 200, "200 OK") : sony_antwort(a, 502, "502 no");
    char konto[9], npwr[13], p[160]; struct stat st;
    if (!zugriff_ps4tr_pfad(ordner, konto, npwr)) return sony_antwort(a, 550, SA("550 kein Trophäen-Fortschritt eines PS4-Spiels", "550 not the trophy progress of a PS4 game"));
    if (!p4_bereit()) return sony_antwort_art(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"), ANTW_REGEL);
    snprintf(p, sizeof p, "%s/trophy.img", ordner);
    if (stat(p, &st) != 0 && errno != ENOENT) { technik("%s: %s", p, strerror(errno)); return sony_antwort(a, 550, SA("550 Fortschritt des Spiels nicht gefunden", "550 the game's progress was not found")); }   /* ein Ordner ohne Abbild (Rest) hält nichts auf (Prüfung 807 P3-3) */
    const int b = p4_belegt(konto);
    if (b > 0) return sony_antwort_art(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"), ANTW_REGEL);
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen - nichts geändert", "550 whether the trophies are open could not be checked - nothing changed"));
    return sony_antwort(a, 200, "200 OK");
}
#ifdef KERN_LOESCHEN
/* NEU 2.1 (F-116): passt Sonys Liste zu den Trophäen? Verglichen werden die Namen; ein Spiel wird nur geöffnet, wenn seine Uhrzeit in der Liste nicht von der PS5
 * stammen kann (F-122, höchstens 20 je Konto) - dann wird der ganze Eintrag verglichen. Damit eine Prüfung, bei der die PS5
 * ausgeht, nicht jedes Nachschauen trifft: ein Merker zählt angefangene Prüfungen, nach zwei unterbrochenen wird dieses Konto nicht mehr geprüft */
static antwort p4_lage_innen(arena *a, const char *konto)
{
    char m[120], grund[300] = ""; ps4tr_spiel *sp = NULL; const unsigned char *d = NULL; size_t n = 0;
    const int bn = p4_alle_spiele(a, konto, &sp);
    if (bn < 0) return sony_antwort(a, 550, SA("550 Trophäen-Ordner des Kontos nicht lesbar", "550 the account's trophy folder is not readable"));
    char img[140]; struct stat st; snprintf(img, sizeof img, "/user/home/%s/trophy/data/sce_trop/trophy.img", konto);
    { char p[140]; int sw[4]; snprintf(p, sizeof p, "/user/home/%s/trophy/data/sce_trop/trpsummary.dat", konto);
      if (stat(p, &st) == 0 && st.st_size > 0 && p4_zusammenfassung(p, sw) != 1) return sony_antwort_art(a, 550, SA("550 Aufbau der Zusammenfassung (trpsummary.dat) unbekannt", "550 layout of the summary (trpsummary.dat) unknown"), ANTW_ANDERS); }   /* ändert Cleanup nie - also auch nicht fragen (Prüfungen 807 P3-5, 808 P3-2) */
    if (lstat(img, &st) != 0 && errno == ENOENT) return sony_antwort(a, 200, a_fmt(a, "200 0 %d 0", bn));   /* gar keine Liste */
    if (bn == 0) {   /* ein Konto, auf dem nie ein PS4-Spiel Trophäen hatte, gar nicht erst einhängen: die Zusammenfassung zählt 0, und der Ordner ist so alt wie der Schlüssel
                      * (.44, 1.1.2027: auf allen Konten ohne PS4-Spiele gleich; jeder angelegte oder gelöschte Spiel-Ordner ändert ihn) */
        char p[140]; struct stat od, sk; int sw[4] = { 0, 0, 0, 0 };
        snprintf(p, sizeof p, "/user/home/%s/trophy/data", konto); const bool o = stat(p, &od) == 0; snprintf(p, sizeof p, "/user/home/%s/trophy/data/sce_trop/sealedkey", konto); const bool s = stat(p, &sk) == 0;
        snprintf(p, sizeof p, "/user/home/%s/trophy/data/sce_trop/trpsummary.dat", konto);
        if (o && s && od.st_mtime <= sk.st_mtime + 120 && p4_zusammenfassung(p, sw) == 1 && !(sw[0] | sw[1] | sw[2] | sw[3])) return sony_antwort(a, 200, "200 0 0 0");
    }
    mkdir(P4_ARBEIT, 0777); snprintf(m, sizeof m, P4_ARBEIT "/lage_%s", konto);
    char z[4] = "0"; { int fd = open(m, O_RDONLY | O_NOFOLLOW); if (fd >= 0) { if (read(fd, z, 1) != 1) z[0] = '0'; close(fd); } }
    if (z[0] >= '2') { technik("%s", m); return sony_antwort(a, 550, SA("550 die Prüfung der PS4-Spiele-Liste wurde schon zweimal unterbrochen - dieses Konto wird nicht mehr geprüft", "550 checking the list of PS4 games was interrupted twice - this account is no longer checked")); }
    z[0]++; { int fd = open(m, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600); if (fd >= 0) { if (write(fd, z, 1) != 1) technik("write %s: %s", m, strerror(errno)); fsync(fd); close(fd); } }
    const int l = p4_liste_holen(a, konto, &d, &n, grund, sizeof grund); int verwaist = 0, fehlend = 0;
    if (l == -2) { unlink(m); return sony_antwort(a, 550, a_fmt(a, "550 %s", grund)); }
    if (l < 0) {   /* ihr Abbild geht nicht auf: kaputt ist sie nur, wenn sich die Trophäen eines Spiels daneben öffnen lassen */
        const int kaputt = p4_kaputt; bool auf = false;
        for (int i = 0; i < bn && i < 3 && !auf; i++) { unsigned char *t = NULL, *r = NULL; size_t tn = 0, rn = 0; char g2[300]; auf = p4_titel_lesen(a_fmt(a, "/user/home/%s/trophy/data/%s", konto, sp[i].npwr), &t, &tn, &r, &rn, g2, sizeof g2) == 0; free(t); free(r); }
        const bool weg = !bn && p4_gegenprobe(a, konto, kaputt);   /* auch sie hängt ein: der Merker bleibt so lange stehen (Prüfung 809 P3-3) */
        unlink(m); technik("%s", grund);
        if (weg) return sony_antwort(a, 200, "200 0 0 2");   /* keine PS4-Trophäen, aber eine kaputte Liste: auch damit lädt die Übersicht nicht */
        return auf ? sony_antwort(a, 200, a_fmt(a, "200 0 %d 1", bn)) : sony_antwort(a, 550, a_fmt(a, "550 %s", grund));
    }
    if (l > 0) {
        char np[13]; const int an = kern_trpuser_anzahl(d, n);
        if (an < 0) { unlink(m); return sony_antwort_art(a, 550, SA("550 Aufbau der Spiele-Liste unbekannt", "550 layout of the game list unknown"), ANTW_ANDERS); }   /* p4_lage hat ihn ins Protokoll geschrieben */
        for (int i = 0; kern_trpuser_name(d, n, i, np); i++) { bool da = false; for (int q = 0; q < bn && !da; q++) if (!strcmp(sp[q].npwr, np)) { da = true; sp[q].drin = true; } if (!da) verwaist++; }
    }
    int falsch = 0, offen = 0, ungeprueft = 0; bool fest = false;   /* ungeprueft (Prüfung 813 P3-1): verdächtige Uhrzeit, aber das Spiel ließ sich nicht öffnen - zählt nie als "in Ordnung" */
    for (int q = 0; q < bn; q++) {
        unsigned char e[TRPUSER_EINTRAG]; const char *g = NULL;
        if (!sp[q].drin) { fehlend++; continue; }
        if (kern_trpuser_eintrag(d, n, sp[q].npwr, e, sizeof e, &g) != 1 || !kern_trpuser_zeit_fremd(e)) continue;
        if (fest || offen >= 20) { ungeprueft++; continue; }
        offen++; const unsigned char *x = p4_eintrag_bauen(a, konto, sp[q].npwr, NULL, NULL, &fest);
        if (!x) { ungeprueft++; continue; }
        if (!memcmp(x, e, sizeof e)) continue;
        falsch++;
        sony_log(memcmp(x + 0xD8, e + 0xD8, 8) ? (SP_EN ? "PS4 trophies: %s (%s) - the time in Sony's game list is not the one stored with the game, the trophy overview of the PS5 does not load like this" : "PS4-Trophäen: %s (%s) - die Uhrzeit in Sonys Spiele-Liste ist nicht die, die beim Spiel steht, so lädt die Trophäen-Übersicht der PS5 nicht")
                                               : (SP_EN ? "PS4 trophies: %s (%s) - the entry in Sony's game list does not match the game" : "PS4-Trophäen: %s (%s) - der Eintrag in Sonys Spiele-Liste passt nicht zum Spiel"), sp[q].npwr, konto);
    }
    unlink(m);
    return sony_antwort(a, 200, a_fmt(a, "200 %d %d 0 %d %d", verwaist, fehlend, falsch, ungeprueft));
}
#endif
static antwort ps4tr_lage(arena *a, const char *konto)   /* "SITE PS4TR-LAGE?" */
{
    if (!p4_konto_ok(konto)) return sony_antwort(a, 550, "550 no");
    if (!p4_bereit()) return sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"));
    if (p4_belegt(konto) != 0) return sony_antwort(a, 550, SA("550 die Trophäen sind gerade geöffnet bzw. unklar", "550 the trophies are open right now or unclear"));
#ifdef KERN_LOESCHEN
    p4_rechte alt; p4_rechte_holen(&alt);
    antwort r = p4_lage_innen(a, konto);
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    return r;
#else
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
static antwort ps4tr_eintrag(arena *a, const char *ordner)   /* "SITE PS4TR-EINTRAG?" */
{
    char konto[9], npwr[13];
    if (!ordner || !zugriff_ps4tr_pfad(ordner, konto, npwr)) return sony_antwort(a, 550, SA("550 kein Trophäen-Fortschritt eines PS4-Spiels", "550 not the trophy progress of a PS4 game"));
    if (!p4_bereit()) return sony_antwort(a, 550, SA("550 die Liste der PS4-Spiele lässt sich hier nicht öffnen", "550 the list of PS4 games cannot be opened here"));
    const int b = p4_belegt(konto);
    if (b > 0) return sony_antwort(a, 550, SA("550 die Trophäen sind gerade geöffnet (Trophäen-Menü oder PS4-Spiel) - erst schließen", "550 the trophies are open right now (trophy menu or PS4 game) - close them first"));
    if (b < 0) return sony_antwort(a, 550, SA("550 ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen", "550 whether the trophies are open could not be checked"));
#ifdef KERN_LOESCHEN
    p4_rechte alt; p4_rechte_holen(&alt);
    antwort r = p4_eintrag_holen(a, konto, npwr);
    p4_aufraeumen();
    p4_rechte_zurueck(&alt);
    return r;
#else
    return sony_antwort(a, 502, "502 in dieser Fassung nicht eingebaut");
#endif
}
