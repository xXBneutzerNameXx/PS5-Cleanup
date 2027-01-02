/* PS5 Cleanup 2.0 - NUR TESTFASSUNG der TV-App (-DTV_TEST, start/bauen_release.sh hg_testlauf; in der Veröffentlichung nicht enthalten, der Bau prüft es).
 * F-073 (da_Chris86 30.12.2026 19:36: Kachelbilder fehlten am Fernseher, im Browser waren sie da - keine Prüfung hat es bemerkt, weil alle nur die Daten
 * ansahen): gibt das wirklich gezeichnete Bild und den Stand des Bildspeichers an den Test-PC. Der Test-PC fragt den Hintergrund auf Port 9111, der reicht es weiter: "B" -> JPEG, "T" -> Text, "X"/"Y" -> Gegenprobe (altes Verhalten) an/aus. Verändert nichts. */
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "../probelauf/fremd/stb_image_write.h"
static const char TVB_MARKE[] = "PS5CLEANUP-TVBILD-TESTFASSUNG";
static pthread_mutex_t tvb_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t tvb_c = PTHREAD_COND_INITIALIZER;
static int tvb_wunsch, tvb_fertig; static unsigned char *tvb_d; static size_t tvb_n, tvb_cap; static char *tvb_t;
static void tvb_raus(void *k, void *d, int n)
{
    (void)k; if (n <= 0) return;
    if (tvb_n + (size_t)n > tvb_cap) { size_t c = (tvb_n + (size_t)n) * 2; unsigned char *x = realloc(tvb_d, c); if (!x) return; tvb_d = x; tvb_cap = c; }
    memcpy(tvb_d + tvb_n, d, (size_t)n); tvb_n += (size_t)n;
}
static bool tvb_genau;
static void tvb_text(void)   /* Hauptfaden: jedes Bild im Bildspeicher und seine Textur */
{
    size_t cap = 96 * 1024, n = 0; char *t = malloc(cap); if (!t) return;
    int kl[3] = { 0, 0, 0 }, ohne = 0, falsch = 0;
    for (int i = 0; i < KK_N; i++) if (kk_c[i].id[0]) kl[kk_klasse(kk_c[i].w, kk_c[i].h)]++;
    n += (size_t)snprintf(t + n, cap - n, "%s %s %s, laeuft als %s, Version %s, Gegenprobe %s\nBildspeicher: klein %d, Raster %d, gross %d, %zu KB klein; Texturen %d; nicht gezeichnet %u, Chip-Fehler %u, neu hochgeladen weil unpassend %u (%s)\n",
                          TVB_MARKE, __DATE__, __TIME__, kennz11(), VERSION_ANZEIGE, surf_test_alt ? "AN" : "aus", kl[0], kl[1], kl[2], kk_bytes / 1024, gz_test_zahl(), gz_test_leer, gz_test_fehler, surf_test_neu, surf_test_text);
    for (int i = 0; i < KK_N && n + 200 < cap; i++) {
        if (!kk_c[i].id[0]) continue;
        int w = 0, h = 0, tw = 0, th = 0; unsigned nr = 0; bool da = kk_c[i].b && gz_test_tex(kk_c[i].b, &w, &h, &tw, &th, &nr);
        const char *m = "";
        if (kk_c[i].b && !da) { ohne++; m = "ohne Textur"; }
        else if (da && (w != kk_c[i].b->w || h != kk_c[i].b->h)) { falsch++; m = "FALSCHE GROESSE"; }
        char ig[80] = "";
        if (tvb_genau && da) {   /* "L": liegt auf dem Chip wirklich dieses Bild? */
            static unsigned char *pf; if (!pf) pf = malloc(1024 * 1024 * 4);
            unsigned m2[4], s[3] = { 0, 0, 0 }; const SDL_Surface *b = kk_c[i].b; unsigned long long q[4] = { 0, 0, 0, 0 };
            if (pf && gz_test_inhalt(b, pf, 1024 * 1024 * 4, m2)) {
                for (int y = 0; y < b->h; y++) for (int x = 0; x < b->w; x++) { const Uint8 *p = (const Uint8 *)b->pixels + y * b->pitch + x * 4; for (int j = 0; j < 4; j++) q[j] += p[j]; }
                for (int j = 0; j < 3; j++) s[j] = (unsigned)(q[j] / ((unsigned long long)b->w * (unsigned long long)b->h));
                unsigned su = s[0] + s[1] + s[2], mu = m2[0] + m2[1] + m2[2], ab = su > mu ? su - mu : mu - su;
                snprintf(ig, sizeof ig, "Chip %u/%u/%u/%u Bild %u/%u/%u%s ", m2[0], m2[1], m2[2], m2[3], s[0], s[1], s[2], ab > 24 || m2[3] < 250 ? " INHALT FALSCH" : "");
                if (ab > 24 || m2[3] < 250) falsch++;
            } else snprintf(ig, sizeof ig, "Chip nicht lesbar ");
        }
        n += (size_t)snprintf(t + n, cap - n, "%s%s %dx%d Bild %dx%d Textur %u %dx%d->%dx%d alt %u %s%s\n", ig, kk_c[i].id, kk_c[i].w, kk_c[i].h, kk_c[i].b ? kk_c[i].b->w : 0, kk_c[i].b ? kk_c[i].b->h : 0,
                              nr, w, h, tw, th, kk_takt - kk_c[i].alt, kk_c[i].b ? "" : "KEIN BILD ", m);
    }
    snprintf(t + n, cap - n, "Summe: ohne Textur %d, falsche Groesse %d\n", ohne, falsch);
    free(tvb_t); tvb_t = t;
}
static void tvb_nach_bild(void)   /* Hauptfaden, gleich vor dem Zeigen (fenster_zeigen): die Fläche lesen, die an den Fernseher geht */
{
    pthread_mutex_lock(&tvb_m); int w = tvb_wunsch; pthread_mutex_unlock(&tvb_m);
    if (!w) return;
    float sk = gz_skala(); int bw = (int)(BREITE * sk + .5f), bh = (int)(HOEHE * sk + .5f), t = bw / 1280 < 1 ? 1 : bw / 1280, nw = bw / t, nh = bh / t; bool ok = false;
    tvb_n = 0;
    if (w == 'B') {
        unsigned char *b = GROSS_MALLOC((size_t)bw * (size_t)bh * 4);
        if (b && gz_test_lesen(b, &bw, &bh)) {
            for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) {   /* Mittelwert, an derselben Stelle abgelegt (das Ziel liegt immer vor der Quelle) */
                unsigned r = 0, g = 0, bl = 0; for (int yy = 0; yy < t; yy++) for (int xx = 0; xx < t; xx++) { const unsigned char *q = b + ((size_t)(y * t + yy) * (size_t)bw + (size_t)(x * t + xx)) * 4; r += q[0]; g += q[1]; bl += q[2]; }
                unsigned char *z = b + ((size_t)y * (size_t)nw + (size_t)x) * 3; unsigned m = (unsigned)(t * t); z[0] = (unsigned char)(r / m); z[1] = (unsigned char)(g / m); z[2] = (unsigned char)(bl / m);
            }
            ok = stbi_write_jpg_to_func(tvb_raus, NULL, nw, nh, 3, b, 85) && tvb_n > 0;
        }
        if (b) stbi_image_free(b);   /* GROSS_MALLOC und stb nehmen denselben Speicher */
    } else { tvb_text(); ok = tvb_t != NULL; }
    pthread_mutex_lock(&tvb_m); tvb_wunsch = 0; tvb_fertig = ok ? 1 : -1; pthread_cond_broadcast(&tvb_c); pthread_mutex_unlock(&tvb_m);
}
static void *tvb_faden(void *x)   /* die App darf auf der PS5 nicht selbst lauschen (30.12.2026 .43: Verbindung verweigert) - sie meldet sich beim Hintergrund (fern.c, tvb_relais) */
{
    (void)x;
    for (;;) {
        int c = socket(AF_INET, SOCK_STREAM, 0); if (c < 0) { SDL_Delay(2000); continue; }
        struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9112);
        if (inet_pton(AF_INET, az_host, &a.sin_addr) != 1 || connect(c, (struct sockaddr *)&a, sizeof a) != 0) { close(c); SDL_Delay(2000); continue; }
        char w = 0; if (recv(c, &w, 1, 0) != 1 || (w != 'B' && w != 'T' && w != 'X' && w != 'Y' && w != 'L')) { close(c); SDL_Delay(300); continue; }
        tvb_genau = w == 'L'; if (w == 'L') w = 'T';
        if (w == 'X' || w == 'Y') { surf_test_alt = w == 'X'; w = 'T'; }   /* X: Gegenprobe an, Y: wieder aus */
        pthread_mutex_lock(&tvb_m); tvb_wunsch = w; tvb_fertig = 0; pthread_mutex_unlock(&tvb_m);
        neu_zeichnen();
        int f = 0; for (int i = 0; i < 400 && !f; i++) { SDL_Delay(25); pthread_mutex_lock(&tvb_m); f = tvb_fertig; pthread_mutex_unlock(&tvb_m); }
        const unsigned char *d = (const unsigned char *)"FEHLER"; size_t n = 6, weg = 0;
        if (f == 1) { if (w == 'B') { d = tvb_d; n = tvb_n; } else { d = (const unsigned char *)tvb_t; n = strlen(tvb_t); } }
        while (weg < n) { ssize_t k = send(c, d + weg, n - weg, 0); if (k <= 0) break; weg += (size_t)k; }
        shutdown(c, SHUT_WR); close(c);
    }
}
static void tvb_starten(void) { tvb_haken = tvb_nach_bild; pthread_t t; if (pthread_create(&t, NULL, tvb_faden, NULL) == 0) pthread_detach(t); }
