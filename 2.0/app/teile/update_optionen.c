/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.0 - Baustein Oberfläche, Teil von app/app.c: Update holen, Optionen.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
static struct { bool offen; int fokus; volatile int stand; char ziel[600], grund[300], datei[256], altinfo[1300], pfad[1024], sha[65]; long long groesse; bool schon_da; } UPD;   /* pfad/sha/groesse: NEU 1.6 (neue Version gleich starten - nur genau die geprüfte Datei) */   /* Update-Dialog; stand 0 Frage, 1 lädt, 2 fertig, 3 Fehler */
static bool upd_neu_startbar(void);   /* NEU 1.6 (steht bei taste_upd11) */
/* =================================================================== NEU 1.1 (da_Chris86 15.11.2026): Update holen
 * Fragt GitHub nach der neuesten Version (wie der Update-Hinweis), lädt die ELF-Datei und prüft sie (Größe, ELF-Kopf, Kennung von PS5
 * Cleanup, SHA-256 aus GitHubs Angabe). Erst dann wird sie neben die laufende gelegt (eigener Name) bzw. ersetzt die alte ("Ja"). Geht
 * etwas schief, bleibt die alte Version unverändert. Testfassungen (ohne KERN_LOESCHEN) laden nur und schreiben nichts. */
typedef struct { uint32_t h[8]; uint64_t n; uint8_t b[64]; size_t bl; } sha256_t;
static const uint32_t SHA_K[64] = { 0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
    0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,
    0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,
    0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,
    0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
#define SHA_R(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static void sha_block(sha256_t *c, const uint8_t *p)
{
    uint32_t w[64], a, b, d, e, f, g, h, cc, t1, t2;
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) w[i] = (SHA_R(w[i - 2], 17) ^ SHA_R(w[i - 2], 19) ^ (w[i - 2] >> 10)) + w[i - 7] + (SHA_R(w[i - 15], 7) ^ SHA_R(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 16];
    a = c->h[0]; b = c->h[1]; cc = c->h[2]; d = c->h[3]; e = c->h[4]; f = c->h[5]; g = c->h[6]; h = c->h[7];
    for (int i = 0; i < 64; i++) {
        t1 = h + (SHA_R(e, 6) ^ SHA_R(e, 11) ^ SHA_R(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
        t2 = (SHA_R(a, 2) ^ SHA_R(a, 13) ^ SHA_R(a, 22)) + ((a & b) ^ (a & cc) ^ (b & cc));
        h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d; c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}
static void sha256(const uint8_t *d, size_t n, char hex[65])
{
    sha256_t c = { { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 }, 0, { 0 }, 0 };
    size_t i = 0; for (; i + 64 <= n; i += 64) sha_block(&c, d + i);
    uint8_t b[128] = { 0 }; size_t r = n - i; memcpy(b, d + i, r); b[r] = 0x80;
    size_t tot = r + 1 + 8 <= 64 ? 64 : 128; uint64_t bits = (uint64_t)n * 8;
    for (int k = 0; k < 8; k++) b[tot - 1 - k] = (uint8_t)(bits >> (8 * k));
    sha_block(&c, b); if (tot == 128) sha_block(&c, b + 64);
    for (int k = 0; k < 8; k++) snprintf(hex + 8 * k, 9, "%08x", c.h[k]);
}
static bool speicher_enthaelt(const char *d, size_t n, const char *s, size_t l)   /* memmem gibt es auf der PS5 nicht */
{
    if (!l || l > n) return false;
    for (size_t i = 0; i + l <= n; i++) if (d[i] == s[0] && !memcmp(d + i, s, l)) return true;
    return false;
}
static const char *upd_alte_elf(arena *a)   /* die Programmdatei von PS5 Cleanup, die "Ja, ersetzen" löscht ("" = keine eindeutige) */
{
    /* NEU 1.3: nach dem Nachschauen aus den gefundenen Kopien, sonst aus der Suche ohne Nachschauen - beide nach derselben Regel
     * (app/upd_suche.c upd_alte_waehlen: ps5cleanup_v<laufende Version>.elf, USB zuerst; sonst eine einzige ohne Versionsnummer; nie eine
     * andere Version, nie eine Kopie des Payload Managers). Bis 1.2: ohne Nachschauen keine (die alte blieb liegen, die Meldung sagte
     * nichts dazu); nach dem Nachschauen die erste .elf-Kopie, am liebsten auf USB - auch eine mit anderer Versionsnummer. */
    int n = K->SCHUTZ.eigene.n;
    {   /* NEU 1.4-2.0 (Codex-Prüfung 538): die ELF in der App (mit ihr startet die App PS5 Cleanup selbst) geht vor - der Selbstschutz
         * führt dort nur den App-Ordner, nicht die Datei; die Suche ohne Nachschauen kennt sie */
        char p[1024]; pthread_mutex_lock(&upd_m); snprintf(p, sizeof p, "%s", upd_alt_such); pthread_mutex_unlock(&upd_m);
        if (!strncmp(p, "/data/homebrew/PSCL00001/", 25)) return a_kopie(a, p);
    }
    if (n > 0) {
        const char **l = malloc(sizeof *l * (size_t)n); int w = -1;
        if (l) { for (int i = 0; i < n; i++) l[i] = K->SCHUTZ.eigene.e[i]; w = upd_alte_waehlen(l, n, VERSION_NUMMER); }
        const char *r = a_kopie(a, l && w >= 0 ? l[w] : "");
        free(l);
        return r;
    }
    char p[1024]; pthread_mutex_lock(&upd_m); snprintf(p, sizeof p, "%s", upd_alt_such); pthread_mutex_unlock(&upd_m);
    return a_kopie(a, p);
}
static const char *upd_ort_name(void)
{
    const char *alt = upd_alte_elf(fa);
    if (txt_beginnt(alt, "/mnt/usb")) return T("USB-Laufwerk", "USB drive");
    if (txt_beginnt(alt, "/mnt/ext")) return T("M.2 bzw. erweiterter Speicher", "M.2 or extended storage");
    if (alt[0]) return T("interne SSD", "internal SSD");
    return T("USB-Laufwerk (wenn eins steckt), sonst intern", "USB drive (if one is plugged in), otherwise internal");
}
/* NEU 2.0 (29.12.2026): für die eine Zeile in den Optionen - der lange Satz davor passte nur ohne Ort, der Ort fiel weg. Genau steht er im Update-Fenster */
static const char *upd_ort_kurz(void)
{
    const char *alt = upd_alte_elf(fa);
    return txt_beginnt(alt, "/mnt/ext") ? T("M.2 oder extern", "M.2 or external") : alt[0] ? upd_ort_name() : T("USB-Laufwerk oder intern", "USB drive or internal");
}
static bool upd_ersetzen;
static void *upd_lade_faden(void *x)
{
    (void)x;
    char g[400] = "", *json = NULL, *elf = NULL; size_t jl = 0, el = 0;
    arena *a = arena_neu();
    const char *fehler = NULL, *ziel = "";
    UPD.altinfo[0] = 0;
    if (!plattform_holen("https://api.github.com/repos/xXBneutzerNameXx/PS5-Cleanup/releases/latest", VERSION_NUMMER, "application/vnd.github+json", &json, &jl, 512 * 1024, g, sizeof g))
        fehler = VERB(a, T("GitHub nicht erreichbar", "GitHub not reachable"), g[0] ? VERB(a, " (", g, ")") : "");
    const char *url = NULL, *digest = NULL, *name = NULL; long long groesse = -1;
    cJSON *j = fehler ? NULL : cJSON_ParseWithLength(json, jl);
    if (!fehler) {
        const cJSON *as = j ? cJSON_GetObjectItemCaseSensitive(j, "assets") : NULL, *e;
        cJSON_ArrayForEach(e, as) {
            const cJSON *n = cJSON_GetObjectItemCaseSensitive(e, "name"), *u = cJSON_GetObjectItemCaseSensitive(e, "browser_download_url");
            if (!cJSON_IsString(n) || !cJSON_IsString(u)) continue;
            const char *nn = n->valuestring; size_t l = strlen(nn);
            if (l < 5 || strcasecmp(nn + l - 4, ".elf") || !strcasestr(nn, "cleanup") || strcasestr(nn, "test") || strcasestr(nn, "simul")) continue;
            name = a_kopie(a, nn); url = a_kopie(a, u->valuestring);
            const cJSON *d = cJSON_GetObjectItemCaseSensitive(e, "digest"), *s = cJSON_GetObjectItemCaseSensitive(e, "size");
            if (cJSON_IsString(d) && txt_beginnt(d->valuestring, "sha256:")) digest = a_kopie(a, d->valuestring + 7);
            if (cJSON_IsNumber(s)) groesse = (long long)s->valuedouble;
            break;
        }
        if (!url) fehler = T("In der neuesten Version ist keine ELF-Datei zu finden.", "No ELF file found in the latest release.");
    }
    if (j) cJSON_Delete(j);
    free(json);
    if (!fehler && !plattform_holen(url, VERSION_NUMMER, "application/octet-stream", &elf, &el, 64u * 1024 * 1024, g, sizeof g))
        fehler = VERB(a, T("Herunterladen ging nicht", "Download failed"), g[0] ? VERB(a, " (", g, ")") : "");
    if (!fehler) {   /* prüfen */
        char hex[65];
        if (el < 1024 || memcmp(elf, "\x7f" "ELF", 4)) fehler = T("Die Datei ist keine ELF-Datei.", "The file is not an ELF file.");
        else if (!digest || groesse < 0) fehler = T("Zur Datei fehlen Prüfsumme oder Größe – ohne sie wird nichts abgelegt.", "Checksum or size missing for the file – nothing is saved without them.");   /* Codex-Prüfung 339 (P2) */
        else if ((long long)el != groesse) fehler = T("Die Datei ist unvollständig.", "The file is incomplete.");
        else if (!speicher_enthaelt(elf, el, KERN_KENNUNG, strlen(KERN_KENNUNG))) fehler = T("Die Datei ist nicht PS5 Cleanup.", "The file is not PS5 Cleanup.");
        else { sha256((const uint8_t *)elf, el, hex); if (strlen(digest) != 64 || strcasecmp(hex, digest)) fehler = T("Prüfsumme stimmt nicht – die Datei ist beschädigt.", "Checksum mismatch – the file is damaged."); }
    }
    if (!fehler) {   /* ablegen */
        if (K->SCHUTZ.eigene.n == 0) upd_alt_suchen();   /* NEU 1.3: frisch suchen - seit der Update-Prüfung kann sich etwas geändert haben */
        const char *alt = upd_alte_elf(a), *ordner;
        bool ersetzen = upd_ersetzen && alt[0];   /* NEU 1.3: ohne eindeutige alte Datei wird nie etwas gelöscht */
        if (alt[0]) ordner = a_kopie_n(a, alt, (size_t)(strrchr(alt, '/') - alt));
        else { struct stat st; ordner = stat("/mnt/usb0", &st) == 0 ? "/mnt/usb0" : plattform_eigener_ort(); }
        char g2[300] = "", wo[1024] = ""; bool da = false, weg = false;
        if (!strncmp(alt, "/data/homebrew/PSCL00001/", 25)) name = a_kopie(a, strrchr(alt, '/') + 1);   /* NEU 1.4-2.0: in der App bleibt der Name, unter dem die App sie startet */
        if (!plattform_update_ablegen(ordner, name, elf, el, alt, ersetzen, wo, sizeof wo, &da, &weg, g2, sizeof g2)) fehler = a_kopie(a, g2);
        else {   /* NEU 1.1 (PS5-Test 15.11.2026): der wirkliche Name (auch _2 ..) und ob sie schon da lag */
            ziel = VERB(a, wo, g2[0] ? VERB(a, " (", g2, ")") : "");
            UPD.schon_da = da;
#if defined(KERN_LOESCHEN) && !defined(VORSCHAU)
            /* NEU 1.6: die abgelegte Datei - "Neue Version starten" gibt sie dem ELF-Loader, aber nur, wenn sie beim Start noch genau die
             * geprüfte ist (Größe + Prüfsumme + Kennung, upd_neu_starten). Die Test-/Simulationsfassung legt nichts ab - dort nie. */
            snprintf(UPD.pfad, sizeof UPD.pfad, "%s", wo); snprintf(UPD.sha, sizeof UPD.sha, "%s", digest); UPD.groesse = groesse;
#endif
            const char *sl = strrchr(wo, '/'); snprintf(UPD.datei, sizeof UPD.datei, "%s", sl ? sl + 1 : wo);
            /* NEU 1.3: ehrlich sagen, was mit der alten Version ist - "gelöscht" nur, wenn das Löschen wirklich geklappt hat */
            if (weg) snprintf(UPD.altinfo, sizeof UPD.altinfo, T(" Die alte Version ist gelöscht: %s.", " The old version has been deleted: %s."), alt);
            else if (alt[0] && strcmp(alt, wo)) snprintf(UPD.altinfo, sizeof UPD.altinfo, T(" Die alte Version bleibt daneben: %s.", " The old version stays next to it: %s."), alt);
            /* NEU 1.8 (da_Chris86 09.12.2026, Bilder vom App-Update 1.6 -> 1.7: "nicht sicher gefunden … bitte selbst löschen", obwohl die alte
             * Datei gerade an derselben Stelle ersetzt wurde): dieselbe Datei überschrieben = ersetzt - nichts selbst zu löschen */
            else if (alt[0] && !strcmp(alt, wo)) snprintf(UPD.altinfo, sizeof UPD.altinfo, "%s", T(" Die alte Version ist dabei ersetzt worden.", " The old version has been replaced."));
            else snprintf(UPD.altinfo, sizeof UPD.altinfo, "%s", T(" PS5 Cleanup hat seine bisherige Programmdatei nicht sicher gefunden – liegt noch eine alte Version da, bitte selbst löschen.",
                                                                  " PS5 Cleanup could not reliably find its current program file – if an old version is still there, please delete it yourself."));
        }
    }
    free(elf);
    snprintf(UPD.ziel, sizeof UPD.ziel, "%s", ziel); snprintf(UPD.grund, sizeof UPD.grund, "%s", fehler ? fehler : "");
    { char z[2300]; snprintf(z, sizeof z, "Update holen: %s%s%s%s", fehler ? "nicht geklappt - " : "fertig - ", fehler ? fehler : ziel, !fehler && UPD.schon_da ? " (lag schon da, nichts doppelt gespeichert)" : "", fehler ? "" : UPD.altinfo); plattform_protokoll_zeile(z); }
    arena_frei(a);
    __atomic_store_n(&UPD.stand, fehler ? 3 : 2, __ATOMIC_RELEASE);
    neu_zeichnen();
    return NULL;
}
static bool satzende(const char *t) { size_t l = t ? strlen(t) : 0; return l && strchr(".!?", t[l - 1]); }
/* NEU 1.1: graue Hinweiszeile unter den Knöpfen, rechts "○ <was Kreis tut>" */
static void upd_hinweiszeile(int x, int y, int w, const char *hinweis, const char *kreis)
{
    int kw2 = textbreite(0, 24, kreis), rx = x + w - kw2, gx = rx - 12 - 42;
    knopf11(KN_O, gx, y - 9, S_GRAU);
    text(rx, y, 0, 24, S_GRAU, kreis);
    if (hinweis[0]) text_passend(x, y, 0, 24, 17, S_GRAU, hinweis, gx - 24 - x);
}
/* NEU 1.8 (da_Chris86 09.12.2026, Bilder vom App-Update 1.6 -> 1.7: in der App hieß es "Zum Starten künftig diese Datei nehmen:
 * ps5cleanup.elf" - dort startet man aber die Kachel): der Text nach dem Ablegen an EINER Stelle - Fernseher, TV-App ("ft") und Browser */
static const char *upd_fertig_text(void)
{
    char un[32]; upd_holen(un, sizeof un);
    if (!strncmp(UPD.ziel, "/data/homebrew/PSCL00001/", 25))   /* in der App: die Kachel startet ab jetzt die neue Version */
        return VERB(fa, a_fmt(fa, T("Die App PS5 Cleanup ist jetzt auf Version %s.", "The PS5 Cleanup app is now on version %s."), un), UPD.altinfo);
    return VERB(fa, UPD.schon_da ? T("Die neue Version lag schon da: ", "The new version was already there: ") : T("Abgelegt: ", "Saved: "), UPD.ziel,
                T(". Zum Starten künftig diese Datei nehmen: ", ". From now on, start this file: "), UPD.datei, ".", UPD.altinfo);
}
/* NEU 1.8 (da_Chris86 09.12.2026: "wenn der User auf 1.7 updatet, da steht so gut wie keine Info"): im Update-Fenster oben ein Streifen
 * "NEU IN x" mit den Punkten (Rückmelde-Server, sonst Release-Notes) - beim Fragen, Laden und Fertig. Fernseher, TV-App (az_upd), Browser (zUpdate). */
#define UPD_STREIFEN 126
static int upd_streifen_hoehe(void) { char (*p)[UPD_NEU_LAENGE] = a_hole(fa, sizeof(char[UPD_PUNKTE][UPD_NEU_LAENGE])); bool s; return neu_punkte_update(p, &s) > 0 ? UPD_STREIFEN : 0; }
static void upd_streifen11(int x, int y, int w, const char *un)
{
    char (*p)[UPD_NEU_LAENGE] = a_hole(fa, sizeof(char[UPD_PUNKTE][UPD_NEU_LAENGE])); bool s = false; int n = neu_punkte_update(p, &s);
    if (n <= 0) return;
    const char *t = p[0]; for (int i = 1; i < n; i++) t = VERB(fa, t, s ? " " : " · ", p[i]);
    flaeche f = F_FELD11(); flaeche_zeichnen(x, y, w, 110, 14, &f);
    text(x + 24, y + 32, 1, 20, S_GOLD, a_fmt(fa, T("NEU IN %s", "NEW IN %s"), un));
    zeilen z = umbrechen(0, 24, t, w - 48);
    for (int q = 0; q < z.n && q < 2; q++) text(x + 24, y + 66 + q * 32, 0, 24, S_TEXT, q == 1 && z.n > 2 ? kuerzen_still(0, 24, zeilen_rest(&z, 1), w - 48) : z.z[q]);
}
static void upd_dialog11(void)
{
    abdunkeln();
    char un[32]; upd_holen(un, sizeof un);
    bool ab = upd_alte_elf(fa)[0] != 0;   /* NEU 1.3: alte Programmdatei eindeutig bekannt - nur dann gibt es "Ja, ersetzen" */
    int sh = upd_streifen_hoehe();   /* NEU 1.8: Streifen "NEU IN x" */
    int st = __atomic_load_n(&UPD.stand, __ATOMIC_ACQUIRE);
    /* 1.8 (Vergleich Fernseher/Browser auf Italienisch: "… quindi non viene" brach ohne Rest ab - der Sinn kehrte sich um): die drei
     * Angaben vorher umbrechen, jede bis zu 3 Zeilen, der Kasten wächst mit; was dann noch nicht passt, endet sichtbar mit "…" */
    const char *k[3] = { "", "", "" }, *v[3] = { "", "", "" }; zeilen zv[3]; int zn[3] = { 0, 0, 0 }, kwb[3] = { 0, 0, 0 }, bh = 276;
    if (st == 0) {
        const char *z1 = VERB(fa, upd_ort_name(), T(" – dort, wo PS5 Cleanup jetzt liegt", " – where PS5 Cleanup is now"));
        { const char *k0[3] = { T("Ort: ", "Location: "), T("Ersetzen: ", "Replace: "), T("Zusätzlich: ", "Additionally: ") };
          const char *v0[3] = { z1, T("Die neue Version wird geladen und geprüft, erst dann wird die alte gelöscht.", "The new version is downloaded and checked, only then is the old one deleted."),
                             T("Die neue Version kommt als eigene Datei daneben, beide bleiben.", "The new version is placed next to it as its own file, both stay.") };
          for (int i = 0; i < 3; i++) { k[i] = k0[i]; v[i] = v0[i]; } }
        if (!ab) {   /* NEU 1.3: alte Programmdatei nicht sicher gefunden - nichts versprechen, was nicht passiert */
            k[1] = T("Alte Version: ", "Old version: "); v[1] = T("PS5 Cleanup hat seine bisherige Programmdatei nicht sicher gefunden – darum wird nichts gelöscht.", "PS5 Cleanup could not reliably find its current program file – so nothing is deleted.");
            k[2] = T("Danach: ", "Afterwards: "); v[2] = T("Die neue Version kommt als eigene Datei daneben. Die alte bitte selbst löschen.", "The new version is placed next to it as its own file. Please delete the old one yourself.");
        }
        int summe = 0;
        for (int i = 0; i < 3; i++) {
            kwb[i] = textbreite(1, 26, k[i]); zv[i] = umbrechen(0, 26, v[i], 1080 - 96 - 48 - kwb[i]);
            zn[i] = zv[i].n < 1 ? 1 : zv[i].n > 3 ? 3 : zv[i].n; summe += zn[i];
        }
        if (summe > 6) bh = 276 + (summe - 6) * 38;   /* bis 6 Zeilen wie bisher (de/en unverändert), jede weitere Zeile macht den Kasten höher */
    }
    int w = 1080, h = 654 + sh + (bh - 276), x = (BREITE - w) / 2, y = (HOEHE - h) / 2;
    gold11(x, y, w, h, 24, 2);
    { flaeche f = { true, V2(180, 0x1E2A38, .8f, 0x141D28, .85f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 2, y + 2, w - 4, h - 4, 22, &f); }
    int cx = x + 48 + 38, cy = y + 48 + 38;
    kreis(cx, cy, 38, 0x3A2A08); ring(cx, cy, 37, 2, S_GOLD); lade_symbol(cx - 18, cy - 18, 36, S_GOLD);
    text(cx + 38 + 22, cy - 2, 3, 44, S_TEXT_W, a_fmt(fa, T("Update auf Version %s", "Update to version %s"), un));
    text(cx + 38 + 22, cy + 40, 0, 28, S_TEXT2, st == 1 ? T("Wird geladen und geprüft …", "Downloading and checking …") : st == 2 ? T("Fertig.", "Done.") : st == 3 ? T("Hat nicht geklappt.", "Did not work.")
                                                     : ab ? VERB(fa, T("Soll die alte Version ", "Replace the old version "), VERSION_NUMMER, T(" ersetzt werden?", "?"))
                                                          : T("Die neue Version kommt neben die alte.", "The new version is placed next to the old one."));
    if (sh) upd_streifen11(x + 48, y + 160, w - 96, un);
    int bx = x + 48, by = y + 160 + sh, bw = w - 96;
    { flaeche f = { false, V1(0xFFFFFF, .05f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx, by, bw, bh, 16, &f); }
    if (st == 0) {
        int yy = by + 24;
        for (int i = 0; i < 3; i++) {
            text(bx + 24, yy + 26, 1, 26, S_TEXT_W, k[i]);
            for (int q = 0; q < zn[i] && q < zv[i].n; q++)
                text(bx + 24 + (q ? 0 : kwb[i]), yy + 26 + q * 38, 0, 26, S_TEXT,
                     q == zn[i] - 1 && zv[i].n > zn[i] ? kuerzen(0, 26, zeilen_rest(&zv[i], q), bw - 48 - (q ? 0 : kwb[i])) : zv[i].z[q]);
            yy += zn[i] * 38 + 10;
        }
    } else {
        const char *t = st == 1 ? T("Bitte warten – gleich fertig.", "Please wait – almost done.") : st == 2 ? upd_fertig_text()
                                                                                                : VERB(fa, UPD.grund, satzende(UPD.grund) ? "" : ".", T(" Die alte Version bleibt unverändert.", " The old version stays unchanged."));
        zeilen z = umbrechen(0, 26, t, bw - 48); for (int q = 0; q < z.n && q < 5; q++) text(bx + 24, by + 24 + 26 + q * 38, 0, 26, st == 3 ? S_GOLD_T : S_TEXT, z.z[q]);
        if (st == 1) { ring(bx + bw - 60, by + bh / 2, 26, 5, 0x2A3644); ring_teil(bx + bw - 60, by + bh / 2, 26, 5, (float)(SDL_GetTicks() % 1200) / 1200.f, S_TUERKIS); lauf_aktiv = true; }
    }
    int ky = by + bh + 24, kh = 100, kw = (bw - 18) / 2;
    if (st == 0) {
        /* NEU 1.1 (PS5-Test 15.11.2026): Blau und ✕ folgen dem Fokus, beide mit ✕ bestätigen; ○ = zurück, nichts tun */
        if (ab) {
            knopf_breit2(bx, ky, kw, kh, UPD.fokus == 0, UPD.fokus == 0, KN_X, T("Ja, ersetzen", "Yes, replace"), T("empfohlen", "recommended"));
            knopf_breit2(bx + kw + 18, ky, kw, kh, UPD.fokus == 1, UPD.fokus == 1, KN_X, T("Nein, zusätzlich ablegen", "No, keep both"),
                         a_fmt(fa, T("ps5cleanup_v%s.elf daneben", "ps5cleanup_v%s.elf next to it"), un));
        } else knopf_breit2(bx, ky, bw, kh, true, true, KN_X, T("Update holen", "Get update"), a_fmt(fa, T("ps5cleanup_v%s.elf kommt daneben", "ps5cleanup_v%s.elf goes next to it"), un));   /* NEU 1.3 */
        upd_hinweiszeile(bx, ky + kh + 40, bw, T("Geht beim Laden etwas schief, bleibt die alte Version unverändert.", "If the download fails, the old version stays unchanged."), T("zurück", "back"));
    } else if (st == 2) {   /* NEU 1.1 (PS5-Test 15.11.2026): gleich beenden, um mit der neuen Version weiterzumachen */
#ifndef VORSCHAU
        if (upd_neu_startbar()) knopf_breit2(bx, ky, kw, kh, UPD.fokus == 0, UPD.fokus == 0, KN_X, T("Neue Version starten", "Start the new version"), T("PS5 Cleanup startet sie selbst", "PS5 Cleanup starts it itself"));   /* NEU 1.6 */
        else
#endif
        knopf_breit2(bx, ky, kw, kh, UPD.fokus == 0, UPD.fokus == 0, KN_X, T("PS5 Cleanup beenden", "Quit PS5 Cleanup"), T("dann die neue Datei starten", "then start the new file"));
        knopf_breit2(bx + kw + 18, ky, kw, kh, UPD.fokus == 1, UPD.fokus == 1, KN_X, T("Weiter mit dieser Version", "Continue with this version"), VERB(fa, T("Version ", "Version "), VERSION_NUMMER));
        upd_hinweiszeile(bx, ky + kh + 40, bw, "", T("weiter mit dieser Version", "continue with this version"));
    } else if (st == 3) knopf_breit(bx, ky, bw, kh, true, true, KN_X, T("Schließen", "Close"));
}
/* NEU 1.6: true = "Neue Version starten" geht (geprüfte Datei abgelegt, echte Fassung) - auch für TV-App und Browser (fern_tv.h) */
static bool upd_neu_startbar(void) { return __atomic_load_n(&UPD.stand, __ATOMIC_ACQUIRE) == 2 && UPD.pfad[0] && UPD.sha[0]; }
static bool upd_neu_starten(char *g, size_t gn)
{
#if !defined(KERN_LOESCHEN) || defined(VORSCHAU)
    snprintf(g, gn, "%s", "-"); return false;   /* UPD.pfad bleibt hier ohnehin leer */
#else
    int fd = open(UPD.pfad, O_RDONLY | O_CLOEXEC);
    if (fd < 0) { snprintf(g, gn, "%s", strerror(errno)); return false; }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || (long long)st.st_size != UPD.groesse || st.st_size < 1024 || st.st_size > (off_t)(64u << 20)) {
        close(fd); snprintf(g, gn, "%s", T("die abgelegte Datei hat sich verändert", "the saved file has changed")); return false; }
    size_t n = (size_t)st.st_size, r = 0; char *d = malloc(n);
    while (d && r < n) { ssize_t k = read(fd, d + r, n - r); if (k <= 0) break; r += (size_t)k; }
    close(fd);
    char hex[65] = "";
    if (d && r == n) sha256((const uint8_t *)d, n, hex);
    if (!d || r != n || strcasecmp(hex, UPD.sha) || !speicher_enthaelt(d, n, KERN_KENNUNG, strlen(KERN_KENNUNG))) {
        free(d); snprintf(g, gn, "%s", T("die abgelegte Datei ist nicht mehr die geprüfte", "the saved file is no longer the checked one")); return false; }
    bool ok = plattform_elf_starten(d, n, g, gn);
    free(d);
    return ok;
#endif
}
static void taste_upd11(int t)
{
    int st = __atomic_load_n(&UPD.stand, __ATOMIC_ACQUIRE);
    if (st == 1) return;
    if (st == 3) { if (t == T_X || t == T_KREIS) UPD.offen = false; return; }
    if (t == T_LINKS) { UPD.fokus = 0; return; } else if (t == T_RECHTS) { UPD.fokus = 1; return; }
    if (t == T_KREIS) { UPD.offen = false; return; }   /* NEU 1.1 (PS5-Test 15.11.2026): ○ immer = zurück, nichts tun */
    if (t != T_X) return;
    if (st == 2) {   /* ✕ auf "PS5 Cleanup beenden" bzw. "Weiter mit dieser Version" */
        UPD.offen = false;
        if (UPD.fokus == 0) {
            if (G.beschaeftigt || A.loescht || G.art != D_KEINER) { kurz(T("Bitte warten, bis die laufende Arbeit fertig ist.", "Please wait until the current task has finished.")); return; }
#ifndef VORSCHAU
            /* NEU 1.6 (da_Chris86 06.12.2026): die neue Version gleich starten - sie bittet beim Start diese Fassung, sich zu beenden */
            if (upd_neu_startbar()) {
                char g[300] = "";
                { char m[400]; protokoll_auf_stick(m, sizeof m); }   /* der Wechsel zur neuen Version steht nachweisbar auf dem Stick */
                if (upd_neu_starten(g, sizeof g)) {
                    ui_log(NULL, a_fmt(fa, TP("Update: die neue Version (%s) ist gestartet – diese Version %s beendet sich.", "Update: the new version (%s) has been started – this version %s quits."), UPD.pfad, VERSION_NUMMER));
                    laeuft = false; return;
                }
                ui_log(NULL, a_fmt(fa, TP("Update: die neue Version ließ sich nicht selbst starten (%s) – bitte die neue Datei selbst starten.", "Update: the new version could not be started automatically (%s) – please start the new file yourself."), g));
            }
#endif
            ui_log(NULL, TP("PS5 Cleanup beendet sich nach dem Update – beim nächsten Mal die neue Datei starten.", "PS5 Cleanup quits after the update – start the new file next time."));
            laeuft = false;
        }
        return;
    }
    {
        upd_ersetzen = UPD.fokus == 0 && upd_alte_elf(fa)[0];   /* NEU 1.3: ohne eindeutige alte Datei nie "ersetzen" (es gibt dann nur "Update holen") */
        UPD.fokus = 0;   /* nach dem Laden steht der Fokus auf "PS5 Cleanup beenden" */
        UPD.stand = 1; UPD.pfad[0] = 0; UPD.sha[0] = 0; UPD.groesse = -1;   /* NEU 1.6: nie eine Datei eines früheren Versuchs starten */
        pthread_t th; if (basis_faden(&th, upd_lade_faden, NULL) == 0) pthread_detach(th); else { UPD.stand = 3; snprintf(UPD.grund, sizeof UPD.grund, "%s", T("Kein Thread frei.", "No thread available.")); }
    }
}
/* =================================================================== NEU 1.1 (Entwurf "Optionen"): ein Menü für Startseite und Auswahl
 * rechts als Tafel: Sprache, Testmodus, (Nochmal nachschauen / Reihenfolge / Ordner), Bedienung im Browser, Protokoll speichern,
 * Rückmeldung geben; darunter Info mit Version und - wenn es eins gibt - "Update holen" (△). */
enum { OP_SPRACHE, OP_TEST, OP_NOCHMAL, OP_SORT, OP_ORDNER, OP_BROWSER, OP_PROT, OP_RM, OP_DEINST, OP_SICHERUNG, OP_SI_WEG };   /* OP_SICHERUNG: NEU 1.9 */   /* 1.7: OP_APP ("Als App installieren") entfernt - die ELF installiert keine App (Entscheidung 23./24.11.2026) */
/* NEU 1.4 (da_Chris86 22.11.2026 21:10): die App mit eigener Kachel - Stand beim Hintergrundteil der ELF (plattform_app_stand). Gefragt wird
 * in einem eigenen Faden, höchstens einmal je Sekunde, solange die Optionen offen sind oder ein Auftrag läuft. */
static struct { pthread_mutex_t m; bool bekannt; int modus; Uint32 zuletzt; bool fragt; } APPS = { PTHREAD_MUTEX_INITIALIZER };   /* 1.7 (Prüfung 639 P3-8): ohne Installier-Auftrag nur noch "App-Betrieb" */
static void *app_stand_faden(void *x)
{
    (void)x;
    char b[1400]; int r = plattform_app_stand(b, sizeof b);
    pthread_mutex_lock(&APPS.m);
    if (r == 0) {
        int da = 0, ak = 0, mo = 0, au = 0, ok = 0; char h[32] = "-";
        if (sscanf(b, "PS5CLEANUP-APP da=%d aktuell=%d helfer=%31s modus=%d auftrag=%d ok=%d", &da, &ak, h, &mo, &au, &ok) == 6) {
            (void)da; (void)ak; (void)au; (void)ok;   /* Format der Antwort bleibt (start/ps5cleanup.c), gebraucht wird nur modus */
            APPS.bekannt = true; APPS.modus = mo;
        }
    } else APPS.bekannt = false;
    APPS.fragt = false; APPS.zuletzt = SDL_GetTicks();
    pthread_mutex_unlock(&APPS.m);
    neu_zeichnen();
    return NULL;
}
static void app_stand_fragen(void)
{
#ifdef ANZEIGE
    return;
#else
    pthread_mutex_lock(&APPS.m);
    bool los = !APPS.fragt && (!APPS.zuletzt || SDL_GetTicks() - APPS.zuletzt >= 1000);
    if (los) APPS.fragt = true;
    pthread_mutex_unlock(&APPS.m);
    if (!los) return;
    pthread_t th;
    if (basis_faden(&th, app_stand_faden, NULL) == 0) pthread_detach(th); else { pthread_mutex_lock(&APPS.m); APPS.fragt = false; pthread_mutex_unlock(&APPS.m); }
#endif
}
static void app_stand_pruefen(void)   /* Hauptschleife: solange die Optionen offen sind, den Stand nachfragen ("Deinstallieren") */
{
    if (optionen_offen) app_stand_fragen();
}
/* NEU 1.4 (da_Chris86 25.11.2026: "es muss für den User schon klar sein, wann er die App löschen kann"): Deinstallieren steht in der App
 * immer in den Optionen. Ohne Nachschauen (der Selbstschutz braucht es) schaut PS5 Cleanup zuerst nach und fragt danach von selbst:
 * 1 = Nachschauen angestoßen, 2 = es läuft/lief; deinst_kette_seit für den Fall, dass es gar nicht anläuft */
static int deinst_kette; static Uint32 deinst_kette_seit;
static int opt_ids11(int *ids)
{
    int n = 0; bool liste = GESUCHT && AUSWAHL_OFFEN && ablauf_verbunden(&A);
    ids[n++] = OP_SPRACHE; ids[n++] = OP_TEST;
    if (!liste && GESUCHT && ablauf_verbunden(&A)) ids[n++] = OP_NOCHMAL;
    if (liste) { ids[n++] = OP_SORT; ids[n++] = OP_ORDNER; }
    ids[n++] = OP_BROWSER; ids[n++] = OP_PROT; ids[n++] = OP_RM;
    ids[n++] = OP_SICHERUNG;   /* NEU 1.9 - hinten, damit die gewohnten Einträge an ihrer Stelle bleiben */
#ifndef NUR_LESEN
    { pthread_mutex_lock(&siu_m); bool si = siu_da && SIU.zeit > 0; pthread_mutex_unlock(&siu_m); if (si) ids[n++] = OP_SI_WEG; }   /* NEU 1.9: nur wenn es eine gibt (nie in der Nur-lesen-Fassung) */
#endif
    /* da_Chris86 24.11.2026: "Als App installieren" gibt es nicht - die App (PSCL00001) wird von ShadowMount/kstuff eingetragen. ELF-Fassung: weder Installieren noch Deinstallieren; App: nur Deinstallieren. */
    { bool als_app; pthread_mutex_lock(&APPS.m); als_app = APPS.bekannt && APPS.modus; pthread_mutex_unlock(&APPS.m);
      if (als_app) ids[n++] = OP_DEINST; }   /* 1.4: überall (auch in der Liste); ohne Nachschauen wird erst nachgeschaut (deinst_kette) */
    return n;
}
static void optionen11(void)
{
    app_stand_fragen();   /* NEU 1.4 */
    abdunkeln();
    int ids[12], n = opt_ids11(ids);
    if (opt_fokus >= n) opt_fokus = n - 1;
    int x = 1080, w = BREITE - R11_X - x, y = R11_O, h = HOEHE - 48 - y;
    karte11(x, y, w, h, 24);
    { flaeche r = { false, V1(0, 0), 0x2A4A7A, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 24, &r); }
    knopf11(KN_OPT, x + 34 + 20 - 21, y + 54, S_TEXT_W);   /* NEU 1.4 (da_Chris86 25.11.2026): dasselbe Zeichen wie die Taste in der Fußleiste */
    text(x + 34 + 40 + 20, y + 54 + 16, 3, 40, S_TEXT_W, T("Optionen", "Options"));
    opt_kostenlos(x + w - 34, y, x + 34 + 40 + 20 + textbreite(3, 40, T("Optionen", "Options")) + 24);   /* E-3012-07 */
    char un[32]; upd_holen(un, sizeof un);
    /* NEU 1.4 (da_Chris86 23.11.2026 16:36: "im Optionsmenü sind die Texte voll abgeschnitten"): ab 9 Einträgen (App: nach dem Nachschauen 9,
     * mit Deinstallieren 10) wurden die Zeilen einzeilig und der Zusatz rechts gekürzt. Jetzt: enger zusammen, Info-Karte flacher, jede Zeile
     * bleibt zweizeilig mit ganzem Text (kleinere Schrift). */
    bool eng = !un[0] && n >= 9;
    int fy = y + h - 34 - 22, ry = y + 100, rg = eng ? 6 : 10;
    bool voll = un[0] && (fy - 34 - 256 - 20 - ry - (n - 1) * rg) / n >= 80;   /* passt die große Update-Karte noch? */
    int ih = eng ? 84 : !un[0] ? 110 : voll ? 256 : 170, iy = fy - 34 - ih;
    int rh = (iy - 20 - ry - (n - 1) * rg) / n; if (rh > 96) rh = 96;
    for (int i = 0; i < n; i++) {
        int yy = ry + i * (rh + rg);
        if (opt_fokus == i) fokus11(x + 32, yy, w - 64, rh, 14, 2); else { flaeche f = F_FELD11(); flaeche_zeichnen(x + 32, yy, w - 64, rh, 14, &f); }
        const char *t1 = "", *t2 = "";
        char a[64];
        switch (ids[i]) {
        case OP_SPRACHE: t1 = T("Sprache", "Language"); t2 = sp_name(SP_SPRACHE); break;
        case OP_TEST: t1 = T("Testmodus", "Test mode");
#ifdef NUR_LESEN
            t2 = T("diese Testversion schaut immer nur nach", "this test version only ever looks");
#else
            t2 = testmodus ? T("an – es wird nur angeschaut", "on – only looking") : T("aus – Löschen ist möglich", "off – deleting is possible");
#endif
            break;
        case OP_NOCHMAL: t1 = T("Nochmal nachschauen", "Scan again"); t2 = T("sucht alles noch einmal", "searches everything again"); break;
        case OP_SORT: t1 = T("Reihenfolge", "Order"); t2 = sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first"); break;
        case OP_ORDNER: t1 = T("Ordner anzeigen", "Show folders"); t2 = ordner_zeigen ? T("an – in der Info-Karte links", "on – in the info card on the left") /* ui_loesch 27.12.2026 (F8): 2.0 - Info-Karte links */ : T("aus", "off"); break;
        case OP_BROWSER: t1 = T("Bedienung im Browser", "Browser control"); if (fern_an()) { fern_adresse(a, sizeof a); t2 = VERB(fa, T("an · ", "on · "), txt_beginnt(a, "http://") ? a + 7 : a); } else t2 = T("nicht verfügbar", "not available"); break;
        case OP_PROT: t1 = T("Protokoll speichern", "Save log");   /* 1.4 (da_Chris86 25.11.2026: ohne USB-Laufwerk stand trotzdem "auf das USB-Laufwerk") */
            t2 = prot_stick_f ? T("schon auf dem USB-Laufwerk · □ ansehen", "already on the USB drive · □ view")
               : plattform_stick_ordner() ? T("auf das USB-Laufwerk · □ ansehen", "to the USB drive · □ view")
               : T("geht mit USB-Laufwerk – keins steckt · □ ansehen", "needs a USB drive – none plugged in · □ view"); break;
        case OP_SI_WEG: t1 = T("Sicherung löschen", "Delete backup"); t2 = T("deine Sicherung dieser PS5 ganz – mit Rückfrage", "your whole backup of this PS5 – with confirmation"); break;
        case OP_SICHERUNG: t1 = T("Sichern & Wiederherstellen", "Back up & restore"); t2 = T("Spielstände, Trophäen, Bilder, App-Daten · Touchpad", "Saves, trophies, captures, app data · touchpad"); break;   /* NEU 1.9 */
        case OP_DEINST: t1 = T("PS5 Cleanup deinstallieren", "Uninstall PS5 Cleanup"); t2 = (GESUCHT && ablauf_verbunden(&A)) ? T("Programm, eigene Daten, Kachel und App – mit Rückfrage", "program, its data, tile and app – asks first") : T("schaut zuerst kurz nach, dann kommt die Rückfrage", "scans first, then asks"); break;
        default: t1 = T("Rückmeldung geben", "Give feedback"); t2 = T("Direkt senden · ohne Internet per QR-Code", "Send directly · without internet via QR code"); break;
        }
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
    /* Info */
    if (un[0]) gold11(x + 32, iy, w - 64, ih, 18, 2); else { flaeche f = F_FELD11(); flaeche_zeichnen(x + 32, iy, w - 64, ih, 18, &f); }
    symbol(SYM_INFO, x + 32 + 24, iy + (eng ? 24 : 36), 34, un[0] ? S_GOLD : S_TEXT2);
    text(x + 32 + 24 + 34 + 22, iy + (eng ? 38 : 52), 3, 28, S_TEXT_W, T("Info", "Info"));
    text(x + 32 + 24 + 34 + 22, iy + (eng ? 68 : 86), 0, 24, S_TEXT2, VERB(fa, T("Version ", "Version "), VERSION_NUMMER, T(" · von da_Chris86", " · by da_Chris86")));
    if (un[0] && !voll) {   /* kompakt: nur der Hinweis auf △ */
        const char *bt = VERB(fa, T("Neues Update: ", "New update: "), un); int bw2 = textbreite(1, 24, bt) + 32, bx2 = x + w - 32 - 24 - bw2;
        rund(bx2, iy + 18, bw2, 40, 20, S_GOLD); text(bx2 + 16, gl11(iy + 18, 40, 24), 1, 24, 0x241A05, bt);   /* NEU 1.1 (PS5-Test 15.11.2026): über der Versionszeile, nicht darauf */
        lade_symbol(x + 32 + 24 + 2, iy + 112, 28, S_GOLD);
        text_passend(x + 32 + 24 + 46, iy + 136, 0, 24, 20, S_TEXT2, VERB(fa, "△ ", T("Update holen", "Get update"), " – ", upd_ort_kurz()), w - 64 - 48 - 46);
    }
    if (un[0] && voll) {
        const char *bt = VERB(fa, T("Neues Update: ", "New update: "), un); int bw2 = textbreite(1, 24, bt) + 32, bx2 = x + w - 32 - 24 - bw2;
        rund(bx2, iy + 18, bw2, 40, 20, S_GOLD); text(bx2 + 16, gl11(iy + 18, 40, 24), 1, 24, 0x241A05, bt);   /* NEU 1.1 (PS5-Test 15.11.2026): über der Versionszeile, nicht darauf */
        int ux = x + 32 + 24, uy = iy + 120, uw = w - 64 - 48, uh = ih - 120 - 24;
        { flaeche f = { false, V1(0xFFFFFF, .05f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(ux, uy, uw, uh, 14, &f); }
        lade_symbol(ux + 20, uy + uh / 2 - 14, 28, S_GOLD);
        text(ux + 20 + 28 + 18, uy + 40, 3, 28, S_TEXT_W, T("Update holen", "Get update"));
        text_passend(ux + 20 + 28 + 18, uy + 76, 0, 24, 20, S_TEXT2, VERB(fa, T("Kommt dorthin, wo PS5 Cleanup jetzt liegt: ", "Goes where PS5 Cleanup is now: "), upd_ort_name()), uw - 20 - 28 - 18 - 80);
        int kx = ux + uw - 20 - 52; flaeche k = { false, V1(0, 0), S_GOLD, 1, 1, 2, 0, 0 }; flaeche_zeichnen(kx, uy + uh / 2 - 21, 52, 42, 10, &k);
        symbol(SYM_KN_DREIECK, kx + 14, uy + uh / 2 - 12, 24, S_GOLD);
    }
    /* Fußleiste der Tafel */
    int kx = x + 32, cy = fy;
    /* NEU 1.4 (da_Chris86 25.11.2026: "das ist alles so blass"): hell und kräftig wie die Fußleiste */
    knopf11(KN_X, kx, cy, S_TEXT_W); kx += 42 + 12; text(kx, gl11(cy - 22, 44, 24), 1, 24, S_TEXT_W, T("Öffnen", "Open")); kx += textbreite(1, 24, T("Öffnen", "Open")) + 32;
    knopf11(KN_O, kx, cy, S_TEXT_W); kx += 42 + 12; text(kx, gl11(cy - 22, 44, 24), 1, 24, S_TEXT_W, T("Schließen", "Close")); kx += textbreite(1, 24, T("Schließen", "Close")) + 32;
    if (un[0]) { knopf11(KN_DREIECK, kx, cy, S_TEXT_W); kx += 42 + 12; text(kx, gl11(cy - 22, 44, 24), 1, 24, S_TEXT_W, T("Update holen", "Get update")); }
    if (UPD.offen) upd_dialog11();
}
