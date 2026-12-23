/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE)
 *
 * ablauf_sichern.c - NEU 1.9 (16.12.2026, doku/ENTWURF_SICHERN_WIEDERHERSTELLEN_1.9.md, Bauplan Schritt C): die Abläufe
 * "Sichern" und "Zurückholen". Gearbeitet wird nur über die Zugriffsschicht (SITE SICHERN-DATEI, ZURUECK-*, DB-*, PS4TR-*,
 * PKG-INSTALL ...) - in der Simulation also nur "auf dem Papier".
 *
 * Aufbau der Sicherung auf dem Ziel (USB-Laufwerk /mnt/usbN oder M.2 /mnt/ext1):
 *   PS5-Cleanup-Sicherung/<Konsole>/inhalt.json                 Inhaltsliste (kern_sicherung_json)
 *   PS5-Cleanup-Sicherung/<Konsole>/staende/<Nr>-<Zeit>/<Pfad>  Dateien eines Stands, Pfad wie auf der Konsole
 * Je Eintrag bleiben der neueste Stand und der davor; ein dritter verdrängt den ältesten (dessen Ordner wird gelöscht).
 * Neueres auf der Konsole wird beim Zurückholen nie still überschrieben (SI_NEUER nur, wenn der Nutzer es selbst anhakt).
 */
#include "ablauf.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

#define KN (a->K)
#define AR (a->K->a)
#define FUER_ALLE(f) for (int _i = 0; _i < KN->Funde.n; _i++) for (eintrag *f = KN->Funde.e[_i]; f; f = NULL)
#define SI_WURZEL "/PS5-Cleanup-Sicherung"
#define SI_RESERVE ABLAUF_SI_RESERVE   /* so viel bleibt auf dem Ziel immer frei (ablauf.h - die Seite rechnet gleich) */

const char *(*kern_konsole_kennung)(arena *a) = NULL;

static void logz(ablauf *a, const char *t) { if (a->ui.log) a->ui.log(a->ui.ctx, t); }
static void stand(ablauf *a, const char *t, double p) { if (a->ui.stand) a->ui.stand(a->ui.ctx, t, p); }
static bool frage_wahl(ablauf *a, const char *text, const char *titel, const char *sicher, const char *gefaehrlich)
{
    bool w = a->ui.frage_wahl ? a->ui.frage_wahl(a->ui.ctx, text, titel, sicher, gefaehrlich) : false;
    /* NEU 1.9 (Prüfung 732 C1.4, da_Chris86 23.12.2026: alles ins Protokoll): jede Frage mit der gewählten Taste - Titel und Taste wie angezeigt */
    logz(a, a_fmt(AR, TP("Frage „%s“ – Antwort: %s", "Question “%s” – answer: %s"), titel ? titel : "", w ? (gefaehrlich ? gefaehrlich : "2") : (sicher ? sicher : "1")));
    return w;
}
/* NEU 1.9 (Entwurf Sichern D: "Wahl USB/M.2 steht als Frage mit roter zweiter Taste - noch ändern"): zwei gleichwertige Wege, nichts Gefährliches */
static bool frage_wahl_neutral(ablauf *a, const char *text, const char *titel, const char *eins, const char *zwei)
{ a->wahl_neutral = true; bool w = frage_wahl(a, text, titel, eins, zwei); a->wahl_neutral = false; return w; }
static void merk_ende(ablauf *a);
static void melden(ablauf *a, const char *kopf, bool ok, const char *text)
{
    merk_ende(a);   /* NEU 1.9: der Lauf ist zu Ende, bevor die Meldung wartet - sonst bliebe die Merkdatei liegen, solange sie offen ist */
    logz(a, VERB(AR, TP("Meldung: ", "Message: "), kopf ? kopf : "", " – ", text ? text : ""));   /* Prüfung 732 C1.4: wie angezeigt */
    if (a->ui.meldung) a->ui.meldung(a->ui.ctx, kopf, ok, text);
    else if (a->ui.fertig) a->ui.fertig(a->ui.ctx, kopf, ok, text, NULL);
}
static antwort bef(ablauf *a, const char *b, const char *p) { zugriff *S = KN->S->z; return S->befehl(S, AR, b, p); }
/* NEU 1.9 (Härtetest .102 19.12.2026, Prüfung 707 P2-1): Befehl mit eigenem Speicher - je Datei blieben sonst rund 2,5 KB bis zum Ende
 * liegen (50.000 Dateien: über 100 MB; geht der Speicher aus, bricht PS5 Cleanup ab) */
static antwort bef_in(ablauf *a, arena *ar, const char *b, const char *p) { zugriff *S = KN->S->z; return S->befehl(S, ar, b, p); }
/* NEU 1.9 (Härtetest .102 19.12.2026: beim Sichern von 100 Apps belegte PS5 Cleanup bis 570 MB, kurz danach ging die Konsole aus): die
 * Speicherbremse seit 1.0.7 (PS5 Cleanup selbst über 150 MB oder Sonys freier Speicher unter 100 MB, app/plattform_ps5.c speicher_knapp)
 * galt nur beim Nachschauen. Jetzt auch hier - sauber anhalten wie beim Abbrechen: bisher Gesichertes bzw. Zurückgeholtes bleibt. */
/* NEU 1.9 (PC-Test test_sicherung_gross 19.12.2026: Zurückholen von 15.000 Dateien belegte 78 MB - bei den 50.000 der Testkonsole wären
 * es über 250 MB, die Bremse hielte jedes Zurückholen an): Dateilisten, die nur zum Vergleichen gebraucht werden (Vergleich beim
 * Zurückholen, Überblick, unveränderte Einträge beim Sichern), entstehen in einem eigenen Speicher (SAR), der danach frei wird. */
static arena *SAR = NULL;
/* dazu (PC-Test 19.12.2026: nach vier Läufen ohne Nachschauen lagen 28 MB alter Inhaltslisten im Speicher): was nur während eines
 * Sicherungslaufs gebraucht wird (gelesene Inhaltsliste, Dateilisten der zu kopierenden Einträge), liegt im Speicher dieses Laufs */
static arena *SAR_LAUF = NULL;
#define SA (SAR ? SAR : SAR_LAUF ? SAR_LAUF : AR)
/* 1.9 (.102 19.12.2026 21:27): Liste zum Zurückholen (gelesene Inhaltsliste + Zeilen) - gehört dem Auftrag; die Oberfläche zeigt die Zeilen,
 * solange sie offen ist. Frei: ablauf_rueck_frei() im Hauptfaden, wenn die Liste zu ist und kein Auftrag läuft (oder beim nächsten Auftrag). */
static arena *RUECK_AR = NULL;
void ablauf_rueck_frei(void) { if (RUECK_AR) { arena_frei(RUECK_AR); RUECK_AR = NULL; } }
static char BREMSE_GRUND[160];   /* "" = keine Bremse in diesem Lauf (PC-Test test_sicherung_gross: ohne Meldung am Bildschirm) */
static bool speicher_halt(ablauf *a)
{
    const char *g = NULL;
    if (KN->abbruch || !zugriff_speicher_knapp || !zugriff_speicher_knapp(&g)) return false;
    snprintf(BREMSE_GRUND, sizeof BREMSE_GRUND, "%s", g ? g : "");
    logz(a, VERB(AR, TP("SICHERHEITSSTOPP – Arbeitsspeicher knapp (", "SAFETY STOP – memory low ("), g ? g : "",
                 TP("). Angehalten.", "). Stopped.")));
    KN->abbruch = true;
    return true;
}
static const char *zs2(arena *ar, const char *x, const char *y) { char t[2] = { ZS_TRENNER, 0 }; return VERB(ar, x, t, y); }
static const char *zs3(arena *ar, const char *x, const char *y, const char *z) { char t[2] = { ZS_TRENNER, 0 }; return VERB(ar, x, t, y, t, z); }
static bool trophae_pfad(const char *p, char konto[9]);
static bool beginnt(const char *p, const char *q) { return strncmp(p, q, strlen(q)) == 0; }

/* ---- Ziele ---------------------------------------------------------------------------------------------------------- */

static const char *konsole(ablauf *a)
{
    const char *k = kern_konsole_kennung ? kern_konsole_kennung(AR) : NULL;
    return k && *k ? k : "PS5";
}
const char *ablauf_sicherung_ordner(ablauf *a, const char *wurzel) { return VERB(AR, wurzel, SI_WURZEL "/", konsole(a)); }

int ablauf_sicherung_ziele(ablauf *a, ablauf_ziel *z, int max)
{
    static const char *const W[] = { "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7", M2, NULL };
    int n = 0;
    if (!KN->S) return 0;
    for (int i = 0; W[i] && n < max; i++) {
        antwort r = bef(a, BEF_FREI_FRAGE, W[i]);
        if (r.code != 200) continue;
        z[n].wurzel = W[i]; z[n].ort = kern_pfad_ort(W[i]); z[n].frei = atoll(r.text + 4);
        antwort c = KN->S->z->cwd(KN->S->z, AR, ablauf_sicherung_ordner(a, W[i]));
        z[n].hat_sicherung = c.code == 250;
        n++;
    }
    return n;
}

/* ---- Dateien eines Eintrags auf der Konsole ------------------------------------------------------------------------- */

typedef struct { si_datei *d; int n, cap; } siliste;
static void d_dazu(arena *ar, siliste *l, const si_datei *d)
{
    if (l->n == l->cap) {
        int c = l->cap ? l->cap * 2 : 32;
        si_datei *neu = a_hole(ar, sizeof(si_datei) * (size_t)c);
        if (l->n) memcpy(neu, l->d, sizeof(si_datei) * (size_t)l->n);
        l->d = neu; l->cap = c;
    }
    l->d[l->n++] = *d;
}
/* STAT?: "200 f|d <Größe> <Modus> <uid> <gid> <Zeit>" */
/* NEU 1.9 (Pruefung 701 P3-6): dreiwertig - 1 = da, 0 = sicher nicht da (550), -1 = unklar (451 Lesefehler o. a.).
 * Ein Lesefehler darf NIE als "fehlt" gelten (sonst wuerde eine vorhandene Trophaeen-Datei ueberschrieben). d ist danach immer gesetzt (0 bei !=1). */
static int stat_holen(ablauf *a, const char *p, si_datei *d)
{
    antwort r = bef_in(a, SA, BEF_STAT_FRAGE, p);
    char art = 0; unsigned mo = 0, u = 0, g = 0; long long gr = 0, zeit = 0;
    memset(d, 0, sizeof *d);
    if (r.code == 200 && sscanf(r.text, "200 %c %lld %o %u %u %lld", &art, &gr, &mo, &u, &g, &zeit) == 6) {
        d->pfad = a_kopie(SA, p); d->ordner = art == 'd'; d->groesse = d->ordner ? 0 : gr; d->modus = mo; d->uid = u; d->gid = g; d->zeit = zeit;
        return 1;
    }
    return r.code == 550 ? 0 : -1;
}
static bool pfad_in(const sliste *l, const char *p) { for (int i = 0; i < l->n; i++) if (!strcmp(l->e[i], p)) return true; return false; }
/* NEU 1.9 (Prüfung 703 P2-2): was beim Sammeln nicht lesbar war - vorher fehlte es still, und der Eintrag zählte als "gesichert" */
static int SAMMEL_FEHLER = 0;
static bool SAMMEL_LOG = false;
static void sammel_fehler(ablauf *a, const char *was, const char *p)
{
    SAMMEL_FEHLER++;
    if (SAMMEL_LOG && SAMMEL_FEHLER <= 5) logz(a, VERB(AR, "      ", was, p));
}
static void sammeln(ablauf *a, const char *p, siliste *l, int tiefe)
{
    si_datei d;
    int s = stat_holen(a, p, &d);
    if (s != 1) { if (s < 0) sammel_fehler(a, TP("nicht lesbar: ", "not readable: "), p); return; }   /* P3-6: Lesefehler nicht wie "da" behandeln */
    d_dazu(SA, l, &d);
    if (!d.ordner) return;
    if (tiefe >= 32) { sammel_fehler(a, TP("zu tief verschachtelt: ", "nested too deep: "), p); return; }
    kdliste k = {0};
    if (KN->S->z->liste(KN->S->z, SA, p, &k).code != 226) { sammel_fehler(a, TP("Ordner nicht lesbar: ", "folder not readable: "), p); return; }
    for (int i = 0; i < k.n; i++) {
        if (k.e[i].link || !strcmp(k.e[i].name, ".") || !strcmp(k.e[i].name, "..")) continue;
        sammeln(a, VERB(SA, p, "/", k.e[i].name), l, tiefe + 1);
    }
}
/* die Pfade eines Eintrags aus seinem Schlüssel "<Bereich>:<Pfad>|<Pfad>..." */
static sliste schluessel_pfade(arena *ar, const char *s)
{
    sliste l = {0};
    const char *p = strchr(s, ':');
    if (!p) return l;
    p++;
    while (*p) {
        const char *e = strchr(p, '|');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n) sl_add(ar, &l, a_kopie_n(ar, p, n));
        p += n; if (*p == '|') p++;
    }
    return l;
}
/* NEU 1.9 (Prüfung 704 P1): was beim Vergleichen auf der PS5 gelesen wird - die Pfade des Schlüssels und dazu jede Wurzel des Stands,
 * die nicht darunter liegt (der mitgesicherte App-Datenspeicher /user/download/<Kennung>; der Schlüssel bleibt wie bei älteren Sicherungen) */
static bool unter_pfad(const char *p, const char *w) { size_t n = strlen(w); return !strncmp(p, w, n) && (p[n] == 0 || p[n] == '/'); }
static sliste vergleich_pfade(arena *ar, const si_eintrag *e)
{
    sliste p = schluessel_pfade(ar, e->schluessel);
    for (int j = 0; e->sn > 0 && j < e->s[0].dn; j++) {
        const char *d = e->s[0].d[j].pfad;
        if (!d || !*d) continue;
        bool drin = false;
        for (int i = 0; i < p.n && !drin; i++) drin = unter_pfad(d, p.e[i]);
        if (drin) continue;
        const char *w = d;   /* die oberste Stufe dieses Teils, die im Stand selbst vorkommt */
        for (int k = 0; k < e->s[0].dn; k++) { const char *o = e->s[0].d[k].pfad; if (o && strlen(o) < strlen(w) && unter_pfad(d, o)) w = o; }
        if (zugriff_sicherung_zurueck_ok(w)) sl_add(ar, &p, w);
    }
    return p;
}
static siliste konsole_stand(ablauf *a, const sliste *pfade)
{
    siliste l = {0};
    for (int i = 0; i < pfade->n; i++) sammeln(a, pfade->e[i], &l, 0);
    return l;
}
/* NEU 1.9 (da_Chris86 21.12.2026 17:09: "immer zäher und langsamer"): eine Datei des gesicherten Stands nach ihrem Pfad finden. Bisher wurde
 * jede Datei mit jeder verglichen - bei Einträgen mit Tausenden Dateien (Playden-Spielordner) Millionen Vergleiche. Jetzt einmal sortiert,
 * dann gesucht. Bei gleichem Pfad (kommt nicht vor) gilt wie bisher die erste. */
typedef struct { const si_datei **p; int n; } si_index;
static int si_pfad_vgl(const void *x, const void *y)
{
    const si_datei *a = *(const si_datei *const *)x, *b = *(const si_datei *const *)y;
    int c = strcmp(a->pfad, b->pfad);
    return c ? c : (a < b ? -1 : a > b);   /* gleicher Pfad: die frühere zuerst */
}
static si_index si_index_neu(const si_stand *s)
{
    si_index x = { NULL, 0 };
    if (s->dn <= 0) return x;
    x.p = malloc(sizeof *x.p * (size_t)s->dn);
    if (!x.p) return x;
    for (int i = 0; i < s->dn; i++) x.p[i] = &s->d[i];
    qsort(x.p, (size_t)s->dn, sizeof *x.p, si_pfad_vgl);
    x.n = s->dn;
    return x;
}
static const si_datei *si_finde(const si_index *x, const si_stand *s, const char *pfad)
{
    if (!x->p) { for (int i = 0; i < s->dn; i++) if (!strcmp(s->d[i].pfad, pfad)) return &s->d[i]; return NULL; }   /* kein Speicher: wie bisher */
    int lo = 0, hi = x->n;   /* die erste mit diesem Pfad */
    while (lo < hi) { int m = lo + (hi - lo) / 2; if (strcmp(x->p[m]->pfad, pfad) < 0) lo = m + 1; else hi = m; }
    return lo < x->n && !strcmp(x->p[lo]->pfad, pfad) ? x->p[lo] : NULL;
}
/* gleich wie der gesicherte Stand nach Pfad, Größe und Zeit (ohne alles neu zu lesen)? */
static bool wie_gesichert(const si_stand *s, const siliste *l)
{
    if (s->dn != l->n) return false;
    si_index x = si_index_neu(s); bool ok = true;
    for (int j = 0; j < l->n && ok; j++) {
        const si_datei *g = si_finde(&x, s, l->d[j].pfad);
        if (!g || g->ordner != l->d[j].ordner) ok = false;
        else if (!g->ordner && (g->groesse != l->d[j].groesse || g->zeit != l->d[j].zeit)) ok = false;
    }
    free(x.p);
    return ok;
}
/* Prüfsummen für den Abgleich beim Zurückholen: nur wo Pfad und Größe zum gesicherten Stand passen (sonst ist es ohnehin anders) */
static void pruefsummen(ablauf *a, const si_stand *s, siliste *l)
{
    si_index x = si_index_neu(s);   /* 1.9 (21.12.2026): suchen statt jeder mit jedem */
    for (int j = 0; j < l->n; j++) {
        si_datei *d = &l->d[j];
        if (d->ordner) continue;
        const si_datei *g = si_finde(&x, s, d->pfad);
        if (!g || g->groesse != d->groesse) continue;
        /* NEU 1.9 (Christian 18.12.2026: die Liste beim Zurückholen lud ewig - "Wird verglichen ... 20 %"): gleiche Größe UND gleiche Zeit
         * gilt wie beim Sichern (wie_gesichert) als unverändert - die Prüfsumme aus der Sicherung gilt, die Datei wird nicht gelesen */
        if (g->zeit == d->zeit && g->sha256[0]) { memcpy(d->sha256, g->sha256, 65); continue; }
        antwort r = bef_in(a, SA, BEF_SHA_FRAGE, d->pfad);
        long long n = 0; char h[65] = "";
        if (r.code == 200 && sscanf(r.text, "200 %lld %64s", &n, h) == 2) memcpy(d->sha256, h, 65);
        else sammel_fehler(a, TP("Prüfsumme nicht lesbar: ", "checksum not readable: "), VERB(SA, d->pfad, " (", r.text ? r.text : "-", ")"));   /* Prüfung 733 P3-4 */
    }
    free(x.p);
}

/* ---- Sonys Listen-Zeilen eines Eintrags (als JSON-Text im Stand) ---------------------------------------------------- */

/* Spielstand-Ordner -> Sonys Liste und Spielname; Aufnahme -> Pfad in der Liste ("/av_contents/...") */
static bool spielstand_liste(arena *ar, const char *p, const char **db, const char **titel)
{
    char benutzer[9] = ""; bool pros = false; char t[65] = "";
    if (!zugriff_spielstand_pfad(p, benutzer, &pros, t)) return false;
    *db = VERB(ar, pros ? "/system_data/savedata_prospero/" : "/system_data/savedata/", benutzer, "/db/user/savedata.db");
    *titel = a_kopie(ar, t);
    return true;
}
static bool ist_medium(const char *p)
{
    if (!beginnt(p, "/user/av_contents/")) return false;
    size_t l = strlen(p);
    return !(l > 5 && (!strcmp(p + l - 5, ".meta") || !strcmp(p + l - 4, ".dat") || !strcmp(p + l - 4, ".ext")));
}
/* Prüfung 715 P2-2: war eine Abfrage von Sonys Liste nicht möglich (nicht lesbar, gesperrt), *fehler = true - der Eintrag gilt dann nicht als
 * gesichert (vorher still übergangen: der Stand zählte als "gesichert", beim Zurückholen fehlte der Listeneintrag). 502 = diese Fassung kann
 * Sonys Listen nicht lesen (Simulation) - kein Fehler. */
/* Prüfung 716 P3-3: *fehler bekommt die Antwort der PS5 (ohne Code) - der Grund steht im Protokoll und in der Schlussmeldung; nach dem
 * ersten Fehler wird nichts mehr abgefragt */
#define ZEILEN_FEHLER(r) do { if ((r).code != 200 && (r).code != 502 && !*fehler) { const char *ft = (r).text && (r).text[0] ? (r).text : "?"; \
        ft += (strlen(ft) > 4 && ft[0] >= '0' && ft[0] <= '9' && ft[3] == ' ') ? 4 : 0; *fehler = a_kopie(AR, ft); } } while (0)
static const char *zeilen_holen(ablauf *a, const eintrag *f, const siliste *l, const char **fehler)
{
    cJSON *w = cJSON_CreateArray();
    for (int i = 0; i < f->PfadeBasis.n && !*fehler; i++) {
        const char *db, *t;
        if (!spielstand_liste(AR, f->PfadeBasis.e[i], &db, &t)) continue;
        antwort r = bef(a, BEF_DB_ZEILEN_FRAGE, zs3(AR, "spielstand", db, t)); ZEILEN_FEHLER(r);
        int n = 0; const char *nl = r.code == 200 ? strchr(r.text, '\n') : NULL;
        if (!nl || sscanf(r.text, "200 %d", &n) != 1 || n <= 0) continue;
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "art", "spielstand"); cJSON_AddStringToObject(o, "db", db); cJSON_AddStringToObject(o, "schluessel", t);
        cJSON_AddStringToObject(o, "sql", nl + 1);
        cJSON_AddItemToArray(w, o);
    }
    for (int j = 0; j < l->n && !*fehler; j++) {
        const si_datei *d = &l->d[j];
        if (d->ordner) continue;
        if (ist_medium(d->pfad)) {
            const char *sl = d->pfad + 5;   /* Sonys Liste nennt die Aufnahme ohne "/user" */
            antwort r = bef(a, BEF_DB_ZEILEN_FRAGE, zs3(AR, "aufnahme", "/system_data/priv/mms/av_content.db", sl)); ZEILEN_FEHLER(r);
            int n = 0; const char *nl = r.code == 200 ? strchr(r.text, '\n') : NULL;
            if (!nl || sscanf(r.text, "200 %d", &n) != 1 || n <= 0) continue;
            cJSON *o = cJSON_CreateObject();
            cJSON_AddStringToObject(o, "art", "aufnahme"); cJSON_AddStringToObject(o, "db", "/system_data/priv/mms/av_content.db");
            cJSON_AddStringToObject(o, "schluessel", sl); cJSON_AddStringToObject(o, "sql", nl + 1);
            cJSON_AddItemToArray(w, o);
        }
    }
    for (int i = 0; i < f->PfadeBasis.n && !*fehler; i++) {   /* PS4-Trophäen: Eintrag in der Spiele-Liste des Gesamtzählers */
        if (!zugriff_ps4tr_pfad(f->PfadeBasis.e[i], NULL, NULL)) continue;
        antwort r = bef(a, BEF_PS4TR_EINTRAG_FRAGE, f->PfadeBasis.e[i]); ZEILEN_FEHLER(r);
        if (r.code != 200 || strlen(r.text) != 4 + 2 * 0x110) continue;
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "art", "ps4tr"); cJSON_AddStringToObject(o, "ordner", f->PfadeBasis.e[i]); cJSON_AddStringToObject(o, "eintrag", r.text + 4);
        cJSON_AddItemToArray(w, o);
    }
    const char *r = NULL;
    if (cJSON_GetArraySize(w) > 0) { char *t = cJSON_PrintUnformatted(w); if (t) { r = a_kopie(AR, t); cJSON_free(t); } }
    cJSON_Delete(w);
    return r;
}

/* ---- Inhaltsliste --------------------------------------------------------------------------------------------------- */

static bool inhalt_lesen(ablauf *a, const char *ordner, si_inhalt *in, const char **grund)
{
    memset(in, 0, sizeof *in); *grund = NULL;
    const unsigned char *d = NULL; size_t n = 0;
    arena *ta = arena_neu();   /* Prüfung 707 P2-1: der Text (rund 10 MB bei 50.000 Dateien) wird nur zum Auswerten gebraucht */
    antwort r = KN->S->z->lies(KN->S->z, ta, VERB(ta, ordner, "/inhalt.json"), &d, &n);
    if (r.code != 226) {
        arena_frei(ta);
        /* Prüfung 708 P2: nur "gibt es sicher nicht" heißt "noch keine Sicherung" - ein Lesefehler (USB, Speicher, Rechte) darf nie dazu
         * führen, dass die alte Liste beim nächsten Sichern überschrieben wird und alle älteren Stände nicht mehr zurückzuholen sind */
        si_datei sd;
        if (stat_holen(a, VERB(AR, ordner, "/inhalt.json"), &sd) == 0) return true;   /* noch keine Sicherung */
        *grund = TP("Inhaltsliste der Sicherung ließ sich nicht lesen – nichts verändert", "backup content list could not be read – nothing changed");
        return false;
    }
    bool ok = kern_sicherung_lesen_n(SA, (const char *)d, n, in, grund);   /* 1.9: ohne zweite Kopie (bei 61.000 Dateien 19 MB) */
    arena_frei(ta);
    return ok;
}
static bool inhalt_schreiben(ablauf *a, const char *ordner, const si_inhalt *in)
{
    /* NEU 1.9 (Härtetest .102 19.12.2026: 100 Apps, 50.000 Dateien - der Speicher wuchs beim Sichern stetig auf über 300 MB): die Liste ist
     * dann rund 10 MB Text und wird alle 20 Einträge neu geschrieben - jeder Text blieb bis zum Ende im Speicher. Jetzt ein eigener Bereich,
     * danach wieder frei. */
    arena *ta = arena_neu();
    const char *t = kern_sicherung_json(ta, in);
    bool ok = false;
    if (t) {
        const char *neu = VERB(ta, ordner, "/inhalt.json.neu");
        bef(a, BEF_SICHERUNG_WEG, neu);   /* liegengebliebene von einem abgebrochenen Lauf */
        if (KN->S->z->schreibe(KN->S->z, ta, neu, t, strlen(t)).code == 226)
            ok = bef(a, BEF_SICHERUNG_ERSETZEN, zs2(ta, neu, VERB(ta, ordner, "/inhalt.json"))).code == 200;
    }
    arena_frei(ta);
    return ok;
}
static void eintrag_dazu(arena *ar, si_inhalt *in, const si_eintrag *e)
{
    si_eintrag *neu = a_hole(ar, sizeof(si_eintrag) * (size_t)(in->n + 1));
    if (in->n) memcpy(neu, in->e, sizeof(si_eintrag) * (size_t)in->n);
    neu[in->n++] = *e; in->e = neu;
}

/* NEU 1.9 (D4, Konsolentest .102 18.12.2026: in "Selbst auswählen" standen "Tool-Kachel: Payload Manager (PLDM00001)" und "   – pldmgr"):
 * die Sicherung merkt sich die Zeile wie in der Löschliste (ohne Ort vorne) und den Namen des Spiels/der App, unter dem sie dort steht */
static const char *anzeige_zeile(ablauf *a, const eintrag *f)
{
    const char *t = kern_zeile(AR, f);
    for (int o = ORT_M2; o <= ORT_USB_LAUFWERK; o++) { const char *v = kern_ort_vorsatz(o); if (v && v[0] && beginnt(t, v)) return t + strlen(v); }
    return t;
}
static const char *block_name(ablauf *a, const eintrag *f) { const eintrag *k = kern_kopf_von(KN, f, f->Kat); return kern_name(AR, k ? k : f); }
/* ---- Sichern -------------------------------------------------------------------------------------------------------- */

/* Ziel wählen: eines -> das; USB und M.2 -> fragen; mehrere USB -> das mit Sicherung, sonst das erste */
static const ablauf_ziel *ziel_waehlen(ablauf *a, ablauf_ziel *z, int n)
{
    const ablauf_ziel *usb = NULL, *m2 = NULL;
    for (int i = 0; i < n; i++) {
        if (z[i].ort == ORT_M2) { if (!m2) m2 = &z[i]; continue; }
        if (!usb || (z[i].hat_sicherung && !usb->hat_sicherung)) usb = &z[i];
    }
    if (usb && m2)
        return frage_wahl_neutral(a, T("Wohin soll die Sicherung?\n\nUSB-Laufwerk – lässt sich abziehen und mitnehmen.\nM.2-SSD – bleibt in der Konsole.",
                               "Where should the backup go?\n\nUSB drive – can be unplugged and taken along.\nM.2 SSD – stays inside the console."),
                          T("Sichern", "Back up"), T("USB-Laufwerk", "USB drive"), T("M.2-SSD", "M.2 SSD")) ? m2 : usb;
    return usb ? usb : m2;
}

/* die Pfade eines Eintrags fürs Sichern (Sichern und Vorschau)
 * NEU 1.9 (Härtetest .102 19.12.2026): eine Spieldatei bringt ihren App-Datenspeicher mit (/user/download/<Kennung>, darin
 * download0.dat - beim Löschen geht er mit, SmAppDaten); ohne ihn fehlte nach dem Zurückholen, was die App unter /download0 ablegt.
 * Der Schlüssel bleibt der alte (nur PfadeBasis) - ältere Sicherungen passen weiter. */
static sliste eintrag_pfade(arena *ar, const eintrag *f)
{
    sliste p = sl_kopie(ar, &f->PfadeBasis);
    if (f->SmDatei && f->SmKachel && f->SmKachel->SmAppDaten && f->SmKachel->SmAppDaten[0] && !pfad_in(&p, f->SmKachel->SmAppDaten))
        sl_add(ar, &p, f->SmKachel->SmAppDaten);
    return p;
}
/* NEU 1.9 (UI 19.12.2026): Fortschritt mit Zahlen - "5 von 13 · 1,4 GB von 2,1 GB – Name" (die Zahlen vorne: ein langer Name wird hinten gekürzt) */
static void zahl_stand(ablauf *a, arena *ar, int i, int n, long long fertig, long long ges, const char *name)
{
    stand(a, a_fmt(ar, T("%d von %d · %s von %s – %s", "%d of %d · %s of %s – %s"), i + 1, n, kern_groesse_text(ar, fertig), kern_groesse_text(ar, ges), name ? name : ""),
          ges ? 100.0 * (double)fertig / (double)ges : 100.0 * i / (n ? n : 1));
}
/* NEU 1.9 (Konsolentest .102 19.12.2026): Fortschritt und Abbrechen mitten in einer großen Datei (zugriff_sicherung_weiter) - vorher stand die
 * Anzeige bei einer 17,6 GB-Datei über 15 Minuten still, und Abbrechen wartete auf ihr Ende */
static long long jetzt_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
/* NEU 1.9: Stand für die Seite "Wird gesichert/zurückgeholt" (ablauf_si_fort_lesen) */
void (*ablauf_wach_halten)(void) = NULL;
static pthread_mutex_t SF_M = PTHREAD_MUTEX_INITIALIZER;
static ablauf_si_fort SF; static ablauf_si_zeile *SF_Z; static int SF_ZN;
#define SF_SETZ(x) do { pthread_mutex_lock(&SF_M); x; pthread_mutex_unlock(&SF_M); } while (0)
bool ablauf_si_fort_lesen(ablauf_si_fort *f, ablauf_si_zeile *z, int von, int max, int *zn)
{
    pthread_mutex_lock(&SF_M);
    *f = SF; int k = 0;
    for (int i = von; z && i < SF_ZN && k < max; i++) z[k++] = SF_Z[i];
    if (zn) *zn = k;
    pthread_mutex_unlock(&SF_M);
    return f->aktiv;
}
static void sf_beginn(int art, int ort, long long frei)
{
    SF_SETZ(free(SF_Z); SF_Z = NULL; SF_ZN = 0; memset(&SF, 0, sizeof SF); SF.aktiv = true; SF.art = art; SF.ort = ort; SF.frei = frei; SF.start_ms = jetzt_ms());
}
static void sf_ende(void) { SF_SETZ(free(SF_Z); SF_Z = NULL; SF_ZN = 0; SF.aktiv = false); }
static void sf_zeilen(ablauf_si_zeile *z, int n) { SF_SETZ(free(SF_Z); SF_Z = z; SF_ZN = z ? n : 0); }   /* z mit malloc, gehört danach SF */
static void kennung_aus(const char *s, char k[10])   /* erste Titelkennung (4 Großbuchstaben + 5 Ziffern) im Text, sonst "" */
{
    k[0] = 0;
    for (const char *p = s; p && *p; p++) {
        int i = 0; while (i < 4 && p[i] >= 'A' && p[i] <= 'Z') i++;
        if (i < 4) continue;
        int j = 0; while (j < 5 && p[4 + j] >= '0' && p[4 + j] <= '9') j++;
        if (j == 5) { memcpy(k, p, 9); k[9] = 0; return; }
    }
}
static long long WACH_T;
static void wach(void) { long long t = jetzt_ms(); if (ablauf_wach_halten && t - WACH_T >= 15000) { WACH_T = t; ablauf_wach_halten(); } }
static struct { ablauf *a; int i, n; long long basis, ges, e_start; const char *name; long long t; } WEITER;
static bool weiter_fn(long long n)
{
    ablauf *a = WEITER.a;
    long long t = jetzt_ms();
    SF_SETZ(SF.fertig = WEITER.basis + n; SF.e_fertig = WEITER.basis + n - WEITER.e_start);
    if (t - WEITER.t >= 250) { WEITER.t = t; arena *x = arena_neu(); zahl_stand(a, x, WEITER.i, WEITER.n, WEITER.basis + n, WEITER.ges, WEITER.name); arena_frei(x); wach(); }
    return !KN->abbruch;
}
/* NEU 1.9 (UI 19.12.2026): die ersten drei nicht gesicherten/zurückgeholten Einträge in der Schlussmeldung - vorher nur "siehe Protokoll" */
typedef struct { const char *t[3]; int n; } nicht_liste;
static void nicht_dazu(ablauf *a, nicht_liste *l, const char *name, const char *grund)
{
    if (l->n < 3) l->t[l->n] = VERB(AR, name && name[0] ? name : "?", " – ", grund);
    l->n++;
}
static const char *nicht_text(ablauf *a, const nicht_liste *l, const char *kopf)
{
    if (l->n <= 0) return "";
    const char *t = kopf && kopf[0] ? VERB(AR, "\n", kopf) : "";
    for (int i = 0; i < l->n && i < 3; i++) t = VERB(AR, t, "\n• ", l->t[i]);   /* 1.9 (Vorschlag 19.12.2026): je Eintrag eine Zeile */
    if (l->n > 3) t = VERB(AR, t, "\n", a_fmt(AR, T("… und %d weitere (siehe Protokoll)", "… and %d more (see log)"), l->n - 3));
    return t;
}
/* NEU 1.9 (Christian 19.12.2026 20:06-20:08): eine Sicherung, die nicht zu Ende kam (Neustart, Absturz), wird beim nächsten Mal still
 * verworfen; der Nutzer bekommt nur den Hinweis, dass die letzte Sicherung nicht fertig wurde. Dafür: Merkdatei im Ordner staende (nur dort
 * darf PS5 Cleanup in der Sicherung löschen) - angelegt zu Beginn, weg am Ende (auch nach Abbrechen); ein Stand, auf den die Inhaltsliste
 * nicht zeigt, ist ein Rest. */
#define MERK_SICHERN "staende/laeuft_sichern"
#define MERK_ZURUECK "staende/laeuft_zurueck"
static bool merk_schreiben(ablauf *a, const char *ordner, const char *name, const char *text)
{
    arena *ta = arena_neu();
    const char *p = VERB(ta, ordner, "/", name);
    bef_in(a, ta, BEF_SICHERUNG_WEG, p);   /* eine alte (die Schicht überschreibt nie) */
    bool ok = KN->S->z->schreibe(KN->S->z, ta, p, text, strlen(text)).code == 226;
    arena_frei(ta);
    return ok;
}
static void merk_weg(ablauf *a, const char *ordner, const char *name) { arena *ta = arena_neu(); bef_in(a, ta, BEF_SICHERUNG_WEG, VERB(ta, ordner, "/", name)); arena_frei(ta); }
static char MERK_ORDNER[300];   /* Ordner der Sicherung dieses Laufs ("" = keine Merkdatei angelegt) */
static const char *MERK_NAME;   /* MERK_SICHERN oder MERK_ZURUECK */
static const char *MERK_REST;   /* Prüfung 716 P2-1: Schlüssel, die beim Ende vorgemerkt bleiben (nicht fertig zurückgeholt) */
static int MERK_HALB;   /* 22.12.2026: davon in DIESEM Lauf halb geblieben (der Rest stammt aus einem früher angehaltenen Zurückholen) */
static const char *MERK_DATEI;  /* Prüfung 717 P3-3: was zuletzt in der Merkdatei steht - steht dort schon das Richtige, nicht löschen und neu schreiben */
static void merk_ende(ablauf *a)
{
    /* Prüfung 716 P2-1: nach Anhalten, Speicherbremse oder Schreibfehler bleibt ein halb zurückgeholter Eintrag vorgemerkt - sonst sähe er
     * unter Sichern wie "geändert" aus und △ ersetzte den guten Stand durch den halben */
    if (MERK_ORDNER[0] && MERK_NAME) {
        if (MERK_REST && MERK_REST[0] && !strcmp(MERK_NAME, MERK_ZURUECK)) {
            int rest = 0; for (const char *c = MERK_REST; *c; c++) if (*c == '\n') rest++;
            if (!((MERK_DATEI && !strcmp(MERK_DATEI, MERK_REST)) || merk_schreiben(a, MERK_ORDNER, MERK_NAME, MERK_REST))) logz(a, TP("   Merkdatei nicht geschrieben", "   marker not written"));
            else if (MERK_HALB > 0)
                logz(a, TP("   Zurückholen nicht ganz fertig – die betroffenen Einträge bleiben vorgemerkt (in der Liste als „nicht fertig zurückgeholt“ markiert)",
                           "   restore not quite finished – the affected entries stay marked (marked “restore did not finish” in the list)"));
            /* 22.12.2026 (da_Chris86): nach einem vollständigen Lauf stand hier dieselbe Meldung - es ging aber um ein früher angehaltenes Zurückholen */
            else logz(a, rest == 1 ? TP("   aus einem früher angehaltenen Zurückholen bleibt 1 Eintrag vorgemerkt (in der Liste als „nicht fertig zurückgeholt“ markiert)",
                                        "   1 entry from an earlier stopped restore stays marked (marked “restore did not finish” in the list)")
                                   : a_fmt(AR, TP("   aus einem früher angehaltenen Zurückholen bleiben %d Einträge vorgemerkt (in der Liste als „nicht fertig zurückgeholt“ markiert)",
                                                  "   %d entries from an earlier stopped restore stay marked (marked “restore did not finish” in the list)"), rest));
        } else merk_weg(a, MERK_ORDNER, MERK_NAME);
    }
    MERK_ORDNER[0] = 0; MERK_REST = NULL; MERK_DATEI = NULL; MERK_HALB = 0;
}
static int reste_weg(ablauf *a, const char *ordner, const si_inhalt *in)   /* Stände ohne Eintrag in der Liste löschen; Zahl */
{
    /* Prüfung 710 P2-2: nur, wenn ein Lauf nachweislich unterbrochen wurde (Merkdatei) - sonst nie (eine fehlende oder alte Liste darf
     * keine fertigen Archive kosten); ohne lesbare Einträge in der Liste nur die halben Teile (".ps5c") */
    si_datei md;
    if (stat_holen(a, VERB(AR, ordner, "/" MERK_SICHERN), &md) != 1) return 0;
    bool nur_halbe = in->n == 0;
    arena *ta = arena_neu(); kdliste k = {0}; int weg = 0;
    /* Prüfung 711 P2-1: die Merkdatei nennt die Zeit des unterbrochenen Laufs - dessen Archive ("…-<Zeit>.tar…") gehören zu keiner Liste,
     * auch wenn es das erste Sichern war (leere Liste). Ohne lesbare Zeit wie bisher nur die halben Teile. */
    const char *lauf = NULL;
    {   const unsigned char *d = NULL; size_t dn = 0;
        if (KN->S->z->lies(KN->S->z, ta, VERB(ta, ordner, "/" MERK_SICHERN), &d, &dn).code == 226 && d && dn > 0 && dn < 32) {
            char t[32]; memcpy(t, d, dn); t[dn] = 0; char *e = NULL; long long z = strtoll(t, &e, 10);
            if (z > 0 && e != t) lauf = a_fmt(ta, "-%lld.tar", z);
        } }
    if (KN->S->z->liste(KN->S->z, ta, VERB(ta, ordner, "/staende"), &k).code == 226)
        for (int j = 0; j < k.n; j++) {
            const char *nm = k.e[j].name;
            if (!strcmp(nm, ".") || !strcmp(nm, "..") || !strcmp(nm, "laeuft_sichern") || !strcmp(nm, "laeuft_zurueck")) continue;
            const char *tar = strstr(nm, ".tar");   /* 1.9: Archiv-Teile X.tar.001 (.ps5c = unfertig) gehören zu staende/X.tar */
            const char *abl = VERB(ta, "staende/", tar ? a_kopie_n(ta, nm, (size_t)(tar - nm) + 4) : nm); bool ref = false;
            size_t nl = strlen(nm); bool unfertig = nl > 5 && !strcmp(nm + nl - 5, ".ps5c");
            for (int q = 0; q < in->n && !ref && !unfertig; q++) for (int s = 0; s < in->e[q].sn && !ref; s++) ref = in->e[q].s[s].ablage && !strcmp(in->e[q].s[s].ablage, abl);
            if (nur_halbe && !unfertig && !(lauf && strstr(nm, lauf))) continue;
            if (!ref && bef_in(a, ta, BEF_SICHERUNG_WEG, VERB(ta, ordner, "/staende/", nm)).code == 200) weg++;
        }
    arena_frei(ta);
    return weg;
}
static void sichern_lauf(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt);
void ablauf_sichern(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt)
{
    a->sicher_still = false; a->neustart_wunsch = false;   /* Prüfung 712 P3-4: nie aus einem früheren Lauf stehen bleiben */
    arena *ra = arena_neu(); SAR_LAUF = ra;   /* Speicher dieses Laufs - am Ende frei, auf jedem Weg */
    MERK_ORDNER[0] = 0; MERK_NAME = MERK_SICHERN;
    sichern_lauf(a, mit_jailbreak, nur_gewaehlt);
    merk_ende(a);   /* zu Ende gekommen (auch abgebrochen) - kein "unterbrochen" (meist schon vor der Schlussmeldung) */
    sf_ende();
    SAR = NULL; SAR_LAUF = NULL; arena_frei(ra);
}
static void sichern_lauf(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt)
{
    ablauf_hintergrund_anhalten(a);
    KN->abbruch = false; BREMSE_GRUND[0] = 0;   /* NEU 1.9: ein früheres Abbrechen bzw. ein Sicherheitsstopp gilt nicht für diesen Lauf */
    stand(a, T("Ziel für die Sicherung wird gesucht …", "Looking for a backup target …"), ABLAUF_UNBESTIMMT);
    ablauf_ziel zl[12]; int zn = ablauf_sicherung_ziele(a, zl, 12);
    if (zn == 0) {
        melden(a, T("Kein Ziel für die Sicherung", "No backup target"), false,
            T("Bitte ein USB-Laufwerk anstecken (exFAT oder FAT32) oder eine M.2-SSD einbauen.", "Please plug in a USB drive (exFAT or FAT32) or install an M.2 SSD."));
        stand(a, T("Kein Ziel für die Sicherung.", "No backup target."), 0);
        return;
    }
    const ablauf_ziel *zi = ziel_waehlen(a, zl, zn);
    const char *ordner = ablauf_sicherung_ordner(a, zi->wurzel);
    logz(a, VERB(AR, TP("Sichern nach ", "Backing up to "), ordner));
    si_inhalt in; const char *grund = NULL;
    if (!inhalt_lesen(a, ordner, &in, &grund)) {
        melden(a, T("Sicherung nicht lesbar", "Backup not readable"), false, grund);
        logz(a, VERB(AR, TP("Inhaltsliste nicht lesbar: ", "Content list not readable: "), in.neuer_format ? TP("Sicherung von einer neueren Version von PS5 Cleanup – bitte aktualisieren", "backup made by a newer version of PS5 Cleanup – please update") : grund ? grund : ""));   /* Prüfung 729 P3-4: Protokoll nie übersetzt */
        return;
    }
    bool vorher = in.n > 0;   /* gab es schon eine Sicherung (für den Text beim Abbrechen) */
    if (!in.konsole) { in.konsole = konsole(a); in.version = "1.9"; }
    { int weg = reste_weg(a, ordner, &in);   /* 1.9: Reste eines unterbrochenen Laufs - still (nur im Protokoll) */
      if (weg) logz(a, a_fmt(AR, TP("Reste einer unterbrochenen Sicherung weggeräumt: %d", "Leftovers of an interrupted backup removed: %d"), weg));
      merk_weg(a, ordner, MERK_SICHERN);
      bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/staende/laeuft_pkg")); bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/staende/laeuft_zaehler")); }   /* Prüfung 711 P3-3 */
    /* Prüfung 710 P3-1: erledigt - der Hinweis "nicht fertig" geht weg, auch wenn dieser Lauf nichts kopiert */
    sf_beginn(1, zi->ort, zi->frei);
    /* was gesichert wird */
    pliste wahl = {0};
    FUER_ALLE(f) if (kern_sicherung_sicherbar(KN, f, mit_jailbreak) && (!nur_gewaehlt || f->SiWahl)) pl_add(AR, &wahl, f);   /* 1.9 (Umbau 19.12.): eigener Haken der Seite Sichern */
    if (wahl.n == 0) {
        melden(a, T("Nichts zu sichern", "Nothing to back up"), true, T("Es gibt gerade nichts, was gesichert werden kann.", "There is nothing that can be backed up right now."));
        return;
    }
    /* 1. Stand auf der Konsole: was hat sich seit der letzten Sicherung geändert? */
    typedef struct { eintrag *f; const char *schl; siliste l; si_eintrag *alt; } aufgabe;
    aufgabe *au = a_hole(AR, sizeof(aufgabe) * (size_t)wahl.n); int an = 0; long long bedarf = 0; int gleich = 0; bool namen_neu = false; int fehler_vorab = 0;
    nicht_liste nicht = {0};
    a->abbrechbar = true;
    for (int i = 0; i < wahl.n; i++) {
        if (KN->abbruch || speicher_halt(a)) break;
        eintrag *f = wahl.e[i];
        stand(a, VERB(AR, T("Wird geprüft: ", "Checking: "), f->Text), 100.0 * i / wahl.n);
        SF_SETZ(SF.i = i; SF.n = wahl.n);
        const char *schl = kern_sicherung_schluessel(AR, f);
        sliste p = eintrag_pfade(AR, f);
        if (a->fw_ungeprueft) {   /* NEU 1.9 (Prüfung 736 P3-4, da_Chris86 23.12.2026: auslassen): PS4-Trophäen brauchen beim Sichern das Einhängen einer
                                   * Kopie von trophy.img - auf einer ungeprüften Firmware nicht; der Eintrag zählt als "nicht gesichert" */
            bool p4 = false;
            for (int q = 0; q < p.n && !p4; q++) p4 = zugriff_ps4tr_pfad(p.e[q], NULL, NULL);   /* alle Pfade des Eintrags (auch seine Teile) */
            if (p4) {
                logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), f->Text,
                             TP(" – PS4-Trophäen werden auf einer ungeprüften Firmware noch nicht gesichert (Einhängen des Trophäen-Abbilds nicht geprüft)",
                                " – PS4 trophies are not backed up yet on an untested firmware (mounting the trophy image is not tested)")));
                fehler_vorab++; nicht_dazu(a, &nicht, block_name(a, f), T("PS4-Trophäen erst nach einem Update von PS5 Cleanup (Firmware noch nicht geprüft)", "PS4 trophies only after a PS5 Cleanup update (firmware not tested yet)"));
                continue;
            }
        }
        SAMMEL_FEHLER = 0; SAMMEL_LOG = true;
        arena *ta = arena_neu(); SAR = ta;
        siliste l = konsole_stand(a, &p);
        SAR = NULL;
        SAMMEL_LOG = false;
        if (SAMMEL_FEHLER) {   /* Prüfung 703 P2-2: nicht alles lesbar - nicht als "gesichert" zählen */
            logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), f->Text, TP(" – nicht alles lesbar (siehe oben)", " – not everything readable (see above)")));
            fehler_vorab++; nicht_dazu(a, &nicht, block_name(a, f), T("nicht alles lesbar", "not everything readable")); arena_frei(ta); continue;
        }
        if (l.n == 0) { arena_frei(ta); continue; }
        si_eintrag *alt = kern_sicherung_finde(&in, schl);
        if (alt && alt->sn > 0 && wie_gesichert(&alt->s[0], &l)) {
            /* NEU 1.9 (D4): unverändert - nur die Namen von heute (ältere Sicherungen hatten die Protokollzeile, ohne Block) */
            const char *nt = anzeige_zeile(a, f), *nb = block_name(a, f);
            if (!alt->text || strcmp(alt->text, nt) || !alt->block || strcmp(alt->block, nb)) { alt->text = nt; alt->block = nb; namen_neu = true; }
            gleich++; arena_frei(ta); continue;
        }
        {   siliste k = {0};   /* wird kopiert: die Liste bleibt bis zum Ende des Laufs */
            k.cap = l.n; k.d = a_hole(SA, sizeof(si_datei) * (size_t)l.n);
            for (int j = 0; j < l.n; j++) { k.d[j] = l.d[j]; k.d[j].pfad = a_kopie(SA, l.d[j].pfad); }
            k.n = l.n;
            arena_frei(ta); l = k; }
        au[an].f = f; au[an].schl = schl; au[an].l = l; au[an].alt = alt; an++;
        for (int j = 0; j < l.n; j++) bedarf += l.d[j].groesse;
    }
    if (KN->abbruch) {
        a->abbrechbar = false; logz(a, TP("Abgebrochen – nichts gesichert.", "Cancelled – nothing backed up.")); stand(a, T("Abgebrochen.", "Cancelled."), 0);
        /* NEU 1.9 (PC-Test test_sicherung_gross): hat die Speicherbremse angehalten, nicht der Nutzer - das muss er sehen */
        if (BREMSE_GRUND[0]) melden(a, T("Sicherung angehalten", "Backup stopped"), false, VERB(AR, BREMSE_GRUND, " – ", T("Abgebrochen – nichts gesichert.", "Cancelled – nothing backed up.")));
        return;
    }
    if (an == 0 && !fehler_vorab) {
        a->abbrechbar = false;
        if (namen_neu && !inhalt_schreiben(a, ordner, &in)) logz(a, TP("Inhaltsliste: neue Namen nicht geschrieben", "Content list: new names not written"));
        melden(a, T("Sicherung ist aktuell", "Backup is up to date"), true,
            a_fmt(AR, gleich == 1 ? T("Seit der letzten Sicherung hat sich nichts geändert (1 Eintrag).", "Nothing has changed since the last backup (1 entry).") : T("Seit der letzten Sicherung hat sich nichts geändert (%d Einträge).", "Nothing has changed since the last backup (%d entries)."), gleich));
        stand(a, T("Sicherung ist aktuell.", "Backup is up to date."), 100);
        return;
    }
    if (an == 0) {   /* Prüfung 704 P3-2: nichts zu kopieren, aber Einträge ließen sich nicht sichern - keine Platzmeldung, kein leerer Katalog */
        a->abbrechbar = false;
        if (namen_neu && !inhalt_schreiben(a, ordner, &in)) logz(a, TP("Inhaltsliste: neue Namen nicht geschrieben", "Content list: new names not written"));
        /* Prüfung 705 P3-2: nur Texte, die es in allen Sprachen gibt (wie die Schlussmeldung unten) */
        const char *text = VERB(AR, a_fmt(AR, T("%d Einträge gesichert", "%d entries backed up"), 0),
            gleich ? a_fmt(AR, T(", %d unverändert", ", %d unchanged"), gleich) : "",
            a_fmt(AR, T(", %d nicht gesichert (siehe Protokoll)", ", %d not backed up (see log)"), fehler_vorab), ".",
            nicht_text(a, &nicht, T("Nicht gesichert: ", "Not backed up: ")));
        logz(a, VERB(AR, T("Sicherung mit Fehlern", "Backup with errors"), " – ", text));
        melden(a, T("Sicherung mit Fehlern", "Backup with errors"), false, text);
        stand(a, T("Sicherung mit Fehlern", "Backup with errors"), 100);
        return;
    }
    if (bedarf + SI_RESERVE > zi->frei) {
        a->abbrechbar = false;
        melden(a, T("Nicht genug Platz", "Not enough space"), false,
            a_fmt(AR, T("Auf dem Ziel ist nicht genug Platz: gebraucht %s, frei %s.\nNimm Haken bei großen Einträgen weg oder schaffe Platz auf dem Laufwerk.",
                        "There is not enough space on the target: needs %s, free %s.\nUntick large entries or free up space on the drive."),
                  kern_groesse_text(AR, bedarf + SI_RESERVE), kern_groesse_text(AR, zi->frei)));
        return;
    }
    if (bef(a, BEF_SICHERUNG_ORDNER, VERB(AR, ordner, "/staende")).code != 200) {
        a->abbrechbar = false;
        melden(a, T("Sicherung nicht möglich", "Backup not possible"), false, T("Auf dem Ziel lässt sich kein Ordner anlegen.", "No folder can be created on the target."));
        return;
    }
    /* 2. kopieren: je Eintrag ein neuer Stand */
    /* 1.9 (Christian 19.12.2026): Merkdatei + Fortschritt; die Inhaltsliste wird NUR am Ende geschrieben (vorher alle 20 Einträge) und alte
     * Stände werden erst danach gelöscht - ein Neustart mittendrin lässt die vorige Sicherung so, wie sie war */
    snprintf(MERK_ORDNER, sizeof MERK_ORDNER, "%s", ordner);
    long long jetzt_lauf = (long long)time(NULL);   /* Prüfung 711 P2-1: dieselbe Zeit wie in den Archivnamen dieses Laufs */
    if (!merk_schreiben(a, ordner, MERK_SICHERN, a_fmt(AR, "%lld\n", jetzt_lauf))) logz(a, TP("   Merkdatei nicht geschrieben (ein Neustart mittendrin würde nicht erkannt)", "   marker not written (a restart midway would not be detected)"));
    {   ablauf_si_zeile *sz = calloc((size_t)(an ? an : 1), sizeof *sz);
        for (int k = 0; sz && k < an; k++) {
            snprintf(sz[k].name, sizeof sz[k].name, "%s", anzeige_zeile(a, au[k].f)); sz[k].f = au[k].f;
            kennung_aus(au[k].schl, sz[k].kennung);
            for (int j = 0; j < au[k].l.n; j++) if (!au[k].l.d[j].ordner) { sz[k].bytes += au[k].l.d[j].groesse; sz[k].dateien++; }
        }
        sf_zeilen(sz, an);
        SF_SETZ(SF.phase = 1; SF.n = an; SF.i = 0; SF.ges = bedarf; SF.fertig = 0; SF.gleich = gleich; SF.fehler = fehler_vorab; SF.start_ms = jetzt_ms()); }
    long long jetzt = jetzt_lauf, kopiert = 0, t_start = jetzt_ms();
    int ok_n = 0, fehler_n = fehler_vorab;
    sliste neu_abl = {0}, alt_weg = {0};   /* Stände dieses Laufs / herausgefallene alte (erst nach der Liste löschen) */
    arena *ea = NULL;   /* Prüfung 707 P2-1: Befehle und Antworten eines Eintrags - nach dem Eintrag frei */
    for (int i = 0; i < an && !KN->abbruch; i++) {
        if (ea) arena_frei(ea);
        ea = arena_neu();
        aufgabe *t = &au[i];
        long long e_bytes = 0; int e_dn = 0; for (int j = 0; j < t->l.n; j++) if (!t->l.d[j].ordner) { e_bytes += t->l.d[j].groesse; e_dn++; }
        SF_SETZ(SF.i = i; if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 1; SF.e_ges = e_bytes; SF.e_fertig = 0; SF.fertig = kopiert; SF.e_dn = e_dn; SF.e_df = 0);
        WEITER.e_start = kopiert; WEITER.t = 0;
        zahl_stand(a, ea, i, an, kopiert, bedarf, t->f->Text);
        wach();
        const char *abl = a_fmt(AR, "staende/%06d-%lld.tar", in.n + i + 1, jetzt);   /* 1.9: ein Archiv je Stand */
        sl_add(AR, &neu_abl, abl);
        bool ok = true;
        { antwort ra = bef_in(a, ea, BEF_ARCHIV_AUF, VERB(ea, ordner, "/", abl));
          if (ra.code != 200) { logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), t->f->Text, " (", ra.text, ")")); ok = false; } }
        for (int j = 0; j < t->l.n && ok && !KN->abbruch && !speicher_halt(a); j++) {
            si_datei *d = &t->l.d[j];
            arena *fa = arena_neu();   /* Prüfung 708 P3-1: je Datei frei - auch ein einzelner Ordner mit 50.000 Dateien */
            WEITER.a = a; WEITER.i = i; WEITER.n = an; WEITER.basis = kopiert; WEITER.ges = bedarf; WEITER.name = t->f->Text;
            zugriff_sicherung_weiter = weiter_fn;
            antwort r = bef_in(a, fa, BEF_ARCHIV_DAZU, d->pfad);
            zugriff_sicherung_weiter = NULL;
            long long vs = 0, n = 0, zeit = 0; char h[65] = ""; unsigned mo, u, g; bool gut;
            if (d->ordner) gut = r.code == 200 && sscanf(r.text, "200 %lld d %o %u %u %lld", &vs, &mo, &u, &g, &zeit) == 5;
            else gut = r.code == 200 && sscanf(r.text, "200 %lld %lld %64s %o %u %u %lld", &vs, &n, h, &mo, &u, &g, &zeit) == 7;
            if (!gut) {
                if (!KN->abbruch) logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), d->pfad, " (", r.text, ")"));
                arena_frei(fa); ok = false; break;
            }
            d->versatz = vs; d->modus = mo; d->uid = u; d->gid = g; d->zeit = zeit;
            { size_t L = strlen(r.text); if (!d->ordner && L > 2 && !strcmp(r.text + L - 2, " P"))   /* 1.9: Protokolldatei lief weiter */
                logz(a, VERB(AR, TP("   Protokolldatei wurde während des Sicherns weiter beschrieben – gesichert ist der Stand vom Beginn: ",
                                    "   log file kept being written during the backup – the state from the start is backed up: "), d->pfad)); }
            /* 1.9 (Konsolentest .102 21.12.2026, Absturz beim Sichern, Kernel-Bericht: strlen in sichern_lauf): r.text liegt in fa - erst nach
             * dem letzten Lesen freigeben (vorher stand arena_frei davor; gab die Arena ihren Speicher ganz zurück, las strlen ins Leere) */
            arena_frei(fa);
            if (!d->ordner) { d->groesse = n; memcpy(d->sha256, h, 65); kopiert += n; }
            SF_SETZ(SF.fertig = kopiert; SF.e_fertig = kopiert - WEITER.e_start; if (!d->ordner) SF.e_df++);
        }
        if (ok && !KN->abbruch) {
            antwort rz = bef_in(a, ea, BEF_ARCHIV_ZU, "");
            if (rz.code != 200) { logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), t->f->Text, " (", rz.text, ")")); ok = false; }
        }
        if (!ok || KN->abbruch) bef_in(a, ea, BEF_ARCHIV_WEG, "");
        if (!ok || KN->abbruch) {
            kopiert = WEITER.e_start;   /* Prüfung 716 P3-3: das Archiv ist wieder weg - zählt nicht als gesichert */
            bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", abl));
            if (!ok && !KN->abbruch) { fehler_n++; nicht_dazu(a, &nicht, block_name(a, t->f), T("Kopieren fehlgeschlagen", "copying failed"));
                                       SF_SETZ(if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 3; SF.fehler++); }
            continue;
        }
        const char *zfehler = NULL; const char *zl = zeilen_holen(a, t->f, &t->l, &zfehler);
        if (zfehler) {   /* Prüfung 715 P2-2, 716 P3-3: mit dem Grund der PS5 */
            bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", abl));
            kopiert = WEITER.e_start;
            logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), t->f->Text, TP(" (Sonys Liste dazu nicht lesbar: ", " (Sony's list for it not readable: "), zfehler, ")"));
            fehler_n++; nicht_dazu(a, &nicht, block_name(a, t->f), VERB(AR, T("Sonys Liste nicht lesbar", "Sony's list not readable"), " – ", T("siehe Protokoll", "see log")));
            SF_SETZ(if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 3; SF.fehler++);
            continue;
        }
        si_stand s = { jetzt, abl, t->l.d, t->l.n, zl };
        if (!t->alt) {
            si_eintrag e; memset(&e, 0, sizeof e);
            e.schluessel = t->schl; e.kat = t->f->Kat; e.text = anzeige_zeile(a, t->f); e.block = block_name(a, t->f); e.jailbreak = t->f->Jailbreak;
            e.ps4tr = t->f->Ps4TrSpiel;
            eintrag_dazu(AR, &in, &e);
            t->alt = &in.e[in.n - 1];
            for (int k = i + 1; k < an; k++) if (au[k].alt) au[k].alt = kern_sicherung_finde(&in, au[k].schl);   /* Feld wurde umkopiert */
        }
        si_stand weg[2]; int wn = kern_sicherung_stand_dazu2(t->alt, &s, kern_sicherung_staende(t->alt->kat ? t->alt->kat : t->f->Kat), weg);
        for (int w = 0; w < wn; w++) if (weg[w].ablage && beginnt(weg[w].ablage, "staende/")) sl_add(AR, &alt_weg, a_kopie(AR, weg[w].ablage));
        ok_n++;
        SF_SETZ(if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 2; SF.fertig_n++);
        logz(a, a_fmt(AR, TP("   gesichert: %s · %s · %d Dateien · %s", "   backed up: %s · %s · %d files · %s"), t->f->Text, t->schl ? t->schl : "-", (int)t->l.n, abl ? abl : "-"));   /* 23.12.2026: Schlüssel, Dateien, Ablage - zum Nachstellen */
    }
    if (ea) arena_frei(ea);
    a->abbrechbar = false;
    long long dauer_s = (jetzt_ms() - t_start + 500) / 1000;
    const char *ziel_t = zi->ort == ORT_M2 ? T("Auf der M.2-SSD", "On the M.2 SSD") : T("Auf dem USB-Laufwerk", "On the USB drive");
    if (KN->abbruch) {   /* 1.9 (Christian 19.12.2026): angehalten = dieser Lauf wird verworfen, die vorige Sicherung bleibt, wie sie war */
        for (int k = 0; k < neu_abl.n; k++) bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", neu_abl.e[k]));
        const char *kopf = T("Sicherung angehalten", "Backup stopped");
        const char *text = VERB(AR, BREMSE_GRUND[0] ? VERB(AR, BREMSE_GRUND, "\n") : "",
            vorher ? a_fmt(AR, T("%d von %d Einträgen waren fertig. Diese Sicherung wird nicht verwendet – deine vorherige bleibt, wie sie war.",
                                 "%d of %d entries were finished. This backup is not used – your previous one stays as it was."), ok_n, an)
                   : a_fmt(AR, T("%d von %d Einträgen waren fertig. Gespeichert wird nur eine vollständige Sicherung – bitte noch einmal sichern.",
                                 "%d of %d entries were finished. Only a complete backup is saved – please back up again."), ok_n, an));
        logz(a, VERB(AR, kopf, " – ", text));
        stand(a, kopf, 0);
        melden(a, kopf, false, text);
        return;
    }
    /* NEU 1.9 (D4): auch unveränderte Einträge bekommen die Namen von heute (ältere Sicherungen hatten die Protokollzeile) */
    for (int k = 0; k < an; k++) { si_eintrag *e = kern_sicherung_finde(&in, au[k].schl); if (e) { e->text = anzeige_zeile(a, au[k].f); e->block = block_name(a, au[k].f); } }
    bool liste_ok = inhalt_schreiben(a, ordner, &in);
    if (liste_ok) for (int k = 0; k < alt_weg.n; k++) bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", alt_weg.e[k]));   /* erst jetzt: die Liste zeigt nicht mehr darauf */
    else for (int k = 0; k < neu_abl.n; k++) bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", neu_abl.e[k]));          /* die alte Liste gilt weiter - neue Stände sind nutzlos */
    long long frei_danach = zi->frei - kopiert; if (frei_danach < 0) frei_danach = 0;
    const char *kopf, *text;
    if (!liste_ok) {
        /* 1.9 (.102 19.12.2026 21:16, Laufwerk umgesteckt): ist das Ziel weg, das auch so sagen */
        arena *ta = arena_neu(); kdliste kl = {0};
        bool ziel_da = KN->S->z->liste(KN->S->z, ta, ordner, &kl).code == 226;
        arena_frei(ta);
        kopf = T("Sicherung nicht gespeichert", "Backup not saved");
        text = !ziel_da ? (zi->ort == ORT_M2 ? T("Die M.2-SSD ist nicht mehr erreichbar. Bitte noch einmal sichern.", "The M.2 SSD can no longer be reached. Please back up again.")
                                             : T("Das USB-Laufwerk ist nicht mehr da – wurde es abgezogen, oder war die PS5 im Ruhemodus? Bitte wieder anstecken bzw. die PS5 aufwecken und noch einmal sichern.",
                                                 "The USB drive is gone – was it unplugged, or was the PS5 in rest mode? Please plug it back in or wake the PS5 and back up again."))
             : vorher ? T("Die Inhaltsliste ließ sich nicht schreiben. Diese Sicherung wird nicht verwendet – deine vorherige bleibt, wie sie war. Bitte noch einmal sichern.",
                          "The content list could not be written. This backup is not used – your previous one stays as it was. Please back up again.")
                      : T("Die Inhaltsliste ließ sich nicht schreiben. Gespeichert wird nur eine vollständige Sicherung – bitte noch einmal sichern.",
                          "The content list could not be written. Only a complete backup is saved – please back up again.");
    } else if (KN->simulation) {
        kopf = T("Sicherung fertig", "Backup finished");
        text = VERB(AR, T("SIMULATION – ", "SIMULATION – "), a_fmt(AR, ok_n == 1 ? T("1 Eintrag würde gesichert", "1 entry would be backed up") : T("%d Einträge würden gesichert", "%d entries would be backed up"), ok_n), ".");
    } else {
        kopf = fehler_n == 1 ? T("Sicherung fertig – mit 1 Ausnahme", "Backup finished – with 1 exception") : fehler_n ? a_fmt(AR, T("Sicherung fertig – mit %d Ausnahmen", "Backup finished – with %d exceptions"), fehler_n)
                        : T("Sicherung fertig", "Backup finished");
        text = VERB(AR,
            ok_n == 1 ? a_fmt(AR, T("1 Eintrag gesichert (%s in %s)", "1 entry backed up (%s in %s)"), kern_groesse_text(AR, kopiert), a_fmt(AR, "%lld:%02lld", dauer_s / 60, dauer_s % 60))
                      : a_fmt(AR, T("%d Einträge gesichert (%s in %s)", "%d entries backed up (%s in %s)"), ok_n, kern_groesse_text(AR, kopiert), a_fmt(AR, "%lld:%02lld", dauer_s / 60, dauer_s % 60)),
            gleich == 1 ? T(", 1 war schon aktuell", ", 1 was already up to date") : gleich ? a_fmt(AR, T(", %d waren schon aktuell", ", %d were already up to date"), gleich) : "", ".",
            nicht_text(a, &nicht, ""),
            fehler_n ? VERB(AR, "\n", T("Alles andere ist gesichert. Details stehen im Protokoll.", "Everything else is backed up. Details are in the log.")) : "",
            "\n", a_fmt(AR, T("%s sind noch %s frei.", "%s, %s is still free."), ziel_t, kern_groesse_text(AR, frei_danach)));
    }
    logz(a, VERB(AR, kopf, " – ", text));
    stand(a, kopf, 100);
    a->sicher_still = liste_ok && !fehler_n && !KN->simulation;   /* 1.9 (da_Chris86 20.12.2026): die Oberfläche zeigt diese Meldung nicht, sie geht zur Startseite */
    melden(a, kopf, liste_ok && !fehler_n, text);
}

/* NEU 1.9 (UI 19.12.2026): Vergleich vor dem Sichern - nur lesen. Ziel: das mit der neuesten Sicherung, sonst das erste (beim Sichern selbst
 * wird bei USB und M.2 gefragt - dort wird ohnehin neu verglichen). Speicher: je Eintrag ein eigener Bereich, heraus kommen nur Zahlen. */
void ablauf_sicherung_vorschau(ablauf *a, arena *aus, ablauf_vorschau *v)
{
    memset(v, 0, sizeof *v); v->ort = -1;
    if (!KN->S) return;
    ablauf_hintergrund_anhalten(a);
    KN->abbruch = false; BREMSE_GRUND[0] = 0;
    arena *ra = arena_neu(); SAR_LAUF = ra;
    stand(a, T("Sicherung wird gesucht …", "Looking for the backup …"), ABLAUF_UNBESTIMMT);
    ablauf_ziel zl[12]; int zn = ablauf_sicherung_ziele(a, zl, 12);
    si_inhalt in; memset(&in, 0, sizeof in);
    const ablauf_ziel *zi = zn > 0 ? &zl[0] : NULL; long long beste = -1; bool lesbar = true;
    for (int i = 0; i < zn; i++) {
        if (!zl[i].hat_sicherung) continue;
        si_inhalt x; const char *grund = NULL;
        if (!inhalt_lesen(a, ablauf_sicherung_ordner(a, zl[i].wurzel), &x, &grund)) { if (zi == &zl[i] || beste < 0) lesbar = false; continue; }
        long long t = 0; for (int k = 0; k < x.n; k++) if (x.e[k].sn > 0 && x.e[k].s[0].zeit > t) t = x.e[k].s[0].zeit;
        if (t > beste) { beste = t; in = x; zi = &zl[i]; lesbar = true; }
    }
    if (zi) { v->ort = zi->ort; v->frei = zi->frei; }
    int n = 0;
    FUER_ALLE(f) if (kern_sicherung_sicherbar(KN, f, true)) n++;
    v->e = a_hole(aus, sizeof(ablauf_vorschau_e) * (size_t)(n ? n : 1));
    a->abbrechbar = true;
    long long vz0 = jetzt_ms(); long long vz_dateien = 0;   /* NEU 1.9 (21.12.2026): wie lange der Vergleich dauert - ins Protokoll */
    FUER_ALLE(f) {
        if (KN->abbruch || speicher_halt(a)) break;
        if (!kern_sicherung_sicherbar(KN, f, true) || v->n >= n) continue;
        arena *ta = arena_neu();
        stand(a, VERB(ta, T("Wird verglichen: ", "Comparing: "), f->Text), 100.0 * v->n / (n ? n : 1));
        ablauf_vorschau_e *e = &v->e[v->n]; memset(e, 0, sizeof *e);
        e->schluessel = kern_sicherung_schluessel(aus, f);
        sliste p = eintrag_pfade(ta, f);
        SAMMEL_FEHLER = 0; SAMMEL_LOG = false;
        SAR = ta; siliste l = konsole_stand(a, &p); SAR = NULL;
        for (int j = 0; j < l.n; j++) if (!l.d[j].ordner) { e->bytes += l.d[j].groesse; e->dateien++; }
        si_eintrag *alt = kern_sicherung_finde(&in, e->schluessel);
        if (alt && alt->sn > 0) e->zeit = alt->s[0].zeit;
        e->zustand = SAMMEL_FEHLER ? -1 : l.n == 0 ? 0 : !(alt && alt->sn > 0) ? SI_FEHLT : wie_gesichert(&alt->s[0], &l) ? SI_GLEICH : SI_ANDERS;
        vz_dateien += l.n;
        arena_frei(ta); v->n++;
    }
    a->abbrechbar = false;
    v->ok = zi && lesbar && !KN->abbruch;
    logz(a, a_fmt(AR, TP("Vergleich mit der Sicherung: %d Einträge%s", "Compared with the backup: %d entries%s"), v->n,
                  !zi ? TP(" – kein Ziel", " – no target") : !lesbar ? TP(" – Inhaltsliste nicht lesbar", " – content list not readable") : KN->abbruch ? TP(" – abgebrochen", " – cancelled") : ""));
    logz(a, a_fmt(AR, TP("Zeit: Vergleich mit der Sicherung %lld ms (%lld Dateien und Ordner auf der PS5 nachgesehen)", "Time: comparing with the backup %lld ms (%lld files and folders checked on the PS5)"),
                  jetzt_ms() - vz0, vz_dateien));
    if (KN->abbruch && BREMSE_GRUND[0]) melden(a, T("Vergleich angehalten", "Comparison stopped"), false, BREMSE_GRUND);
    SAR = NULL; SAR_LAUF = NULL; arena_frei(ra);
    stand(a, NULL, 0);
    if (!BREMSE_GRUND[0] && ablauf_verbunden(a)) ablauf_hintergrund_starten(a);   /* Prüfung 709 P3-1: auch nach abgebrochenem Vergleich - nur nicht bei knappem Speicher */
}

/* ---- Zurückholen ---------------------------------------------------------------------------------------------------- */

/* Sicherung lesen und je Eintrag den Zustand gegen die Konsole bestimmen (für die Liste in der Oberfläche).
 * Vorbelegt angehakt: was fehlt oder abweicht (SI_FEHLT, SI_ANDERS) - nie, was auf der Konsole neuer ist. */
/* 1.9 (Konsolentest .102 19.12.2026): ältere Sicherungen haben Kacheln ohne app.pkg (Tool-/ShadowMount-Kachel) - davon kommt keine Datei
 * zurück (Sony legt /user/app selbst an, das Programm trägt seine Kachel selbst ein). Solche Einträge werden weder angeboten noch gezählt. */
static bool kommt_zurueck(const si_eintrag *e)
{
    /* Prüfung 723 (P3): eine ältere Sicherung kann PS5 Cleanup selbst enthalten - nie zurückholen (legte eine alte Fassung über die laufende) */
    /* Prüfung 724 (P2): nur, wenn ALLES im Eintrag PS5 Cleanup ist - ein eigener Ordner mit einer alten ps5cleanup*.elf neben anderen
     * Programmen kommt weiter zurück (sonst fiele der ganze Ordner weg) */
    {   int alle = 0, cl = 0;
        for (int j = 0; e->sn > 0 && j < e->s[0].dn; j++) { if (e->s[0].d[j].ordner || !e->s[0].d[j].pfad) continue; alle++; if (kern_sicherung_cleanup_pfad(e->s[0].d[j].pfad)) cl++; }
        if (alle > 0 && cl == alle) return false; }
    for (int j = 0; e->sn > 0 && j < e->s[0].dn; j++) {
        const si_datei *d = &e->s[0].d[j];
        if (d->ordner || !d->pfad) continue;
        if (zugriff_sicherung_zurueck_ok(d->pfad) || (beginnt(d->pfad, "/user/app/") && strlen(d->pfad) == 10 + 9 + 8 && !strcmp(d->pfad + 19, "/app.pkg"))) return true;
    }
    return false;
}
int ablauf_rueck_liste(ablauf *a, const char *wurzel, ablauf_rueck **aus, const char **grund)
{
    *aus = NULL; *grund = NULL;
    const char *ordner = ablauf_sicherung_ordner(a, wurzel);
    si_inhalt *in = a_hole(SA, sizeof *in);   /* 1.9: SA = Speicher des Auftrags (RUECK_AR) */
    if (!inhalt_lesen(a, ordner, in, grund)) return -1;
    if (in->n == 0) return 0;
    ablauf_rueck *r = a_hole(SA, sizeof(ablauf_rueck) * (size_t)in->n);
    memset(r, 0, sizeof(ablauf_rueck) * (size_t)in->n);
    /* 1.9 (Christian 19.12.2026 20:08): ein unterbrochenes Zurückholen - dessen Einträge sind beim nächsten Mal angehakt und werden komplett
     * überschrieben (keine Rückfrage wegen "auf der PS5 neuer"); die Merkdatei nennt ihre Schlüssel */
    sliste erneut = {0};
    {   const unsigned char *d = NULL; size_t dn = 0; arena *ta = arena_neu();
        if (KN->S->z->lies(KN->S->z, ta, VERB(ta, ordner, "/" MERK_ZURUECK), &d, &dn).code == 226 && d) {
            const char *t = a_kopie_n(SA, (const char *)d, dn);
            for (const char *p = t; *p; ) { const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p); if (l) sl_add(SA, &erneut, a_kopie_n(SA, p, l)); if (!e) break; p = e + 1; }
        }
        arena_frei(ta); }
    for (int i = 0; i < in->n; i++) {
        si_eintrag *e = &in->e[i];
        if (KN->abbruch || speicher_halt(a)) break;   /* Prüfung 698 (P3-1): Seite beim Laden geschlossen - nicht zu Ende vergleichen (rueck_laden meldet "Abgebrochen") */
        stand(a, VERB(AR, T("Wird verglichen: ", "Comparing: "), e->text ? e->text : ""), 100.0 * i / in->n);
        if (!kommt_zurueck(e)) { r[i].e = NULL; continue; }
        sliste p = vergleich_pfade(SA, e);   /* Prüfung 704 P1: samt App-Datenspeicher */
        arena *ta = arena_neu(); SAR = ta;
        SAMMEL_FEHLER = 0; SAMMEL_LOG = true;   /* Prüfung 732 B1: ein Lesefehler darf nie als "fehlt" oder "anders" gelten (Zeile 118) */
        siliste l = konsole_stand(a, &p);
        SAMMEL_LOG = false;
        bool unklar = SAMMEL_FEHLER > 0;
        if (!unklar) { SAMMEL_LOG = true; pruefsummen(a, &e->s[0], &l); SAMMEL_LOG = false; unklar = SAMMEL_FEHLER > 0; }
        r[i].e = e; r[i].ordner = ordner; r[i].zustand = unklar ? -1 : kern_sicherung_zustand(&e->s[0], l.d, l.n);
        if (unklar) logz(a, VERB(AR, TP("   Vergleich unsicher – auf der PS5 nicht alles lesbar (siehe oben): ", "   comparison uncertain – not everything readable on the PS5 (see above): "), e->text ? e->text : e->schluessel));
        /* 1.9 (da_Chris86 22.12.2026 22:50: "wie kann der Stand auf der PS5 neuer sein?"): Trophäen-Dateien schreibt die PS5 selbst neu (verschlüsselt,
         * auch ohne neue Trophäe) - am Inhalt ist "gleich" nicht erkennbar. Vorhandene werden beim Zurückholen nie überschrieben: liegt jede gesicherte
         * Datei schon auf der PS5, kommt nichts zurück -> "schon da" statt "auf der PS5 neuer" */
        if (r[i].zustand == SI_NEUER || r[i].zustand == SI_ANDERS) {
            char k[9]; bool tro = false; for (int j = 0; j < p.n && !tro; j++) tro = trophae_pfad(p.e[j], k);
            bool alle = tro;
            for (int t = 0; alle && t < e->s[0].dn; t++) {
                if (e->s[0].d[t].ordner || !e->s[0].d[t].pfad) continue;
                bool gef = false; for (int q = 0; q < l.n && !gef; q++) gef = !l.d[q].ordner && l.d[q].pfad && !strcmp(l.d[q].pfad, e->s[0].d[t].pfad);
                alle = gef;
            }
            if (alle) r[i].zustand = SI_GLEICH;
        }
        SAR = NULL; arena_frei(ta);
        r[i].wahl = r[i].zustand == SI_FEHLT || r[i].zustand == SI_ANDERS;
        if (h_hat(&erneut, e->schluessel)) {   /* 1.9: aus einem unterbrochenen Zurückholen */
            r[i].erneut = true; r[i].wahl = true;
            {   arena *ta = arena_neu();   /* halb geschriebene Dateien daneben (".ps5c") weg - auch wenn der Nutzer den Eintrag abwählt */
                for (int s = 0; s < e->sn; s++) for (int j = 0; j < e->s[s].dn; j++)
                    if (!e->s[s].d[j].ordner) bef_in(a, ta, BEF_ZURUECK_REST, e->s[s].d[j].pfad);
                arena_frei(ta); }
            if (r[i].zustand == SI_NEUER || r[i].zustand == SI_GLEICH) r[i].zustand = SI_ANDERS;
        }
        { char k[9]; bool tro = false;   /* Prüfung 700 P2-3: vorhandene Trophäen-Dateien werden nie überschrieben - nicht vorbelegen */
          for (int j = 0; j < p.n && !tro; j++) tro = trophae_pfad(p.e[j], k);
          if (tro && r[i].zustand != SI_FEHLT) r[i].wahl = false; }
    }
    if (KN->abbruch) { *aus = NULL; return 0; }
    int m = 0;   /* die nicht angebotenen heraus */
    for (int i = 0; i < in->n; i++) if (r[i].e) r[m++] = r[i];
    *aus = r;
    return m;
}

void ablauf_sicherung_ueberblick(ablauf *a, ablauf_ueberblick *u)
{
    memset(u, 0, sizeof *u); u->ort = -1;
    if (!KN->S) return;
    ablauf_ziel z[10]; int n = ablauf_sicherung_ziele(a, z, 10);
    u->geprueft = true; u->ziele = n;
    arena *ta = arena_neu(); SAR = ta;   /* nur Zahlen kommen heraus - die gelesene Liste wird danach frei */
    for (int i = 0; i < n; i++) {
        if (!z[i].hat_sicherung) continue;
        {   const char *o = ablauf_sicherung_ordner(a, z[i].wurzel); si_datei md;   /* 1.9: Merkdatei eines unterbrochenen Laufs */
            if (stat_holen(a, VERB(SA, o, "/" MERK_SICHERN), &md) == 1) u->si_unterbrochen = true;
            if (stat_holen(a, VERB(SA, o, "/" MERK_ZURUECK), &md) == 1) u->zu_unterbrochen = true; }
        si_inhalt in; const char *grund = NULL;
        if (!inhalt_lesen(a, ablauf_sicherung_ordner(a, z[i].wurzel), &in, &grund)) { u->unlesbar = true; if (in.neuer_format) u->neuer_version = true; continue; }   /* Prüfung 729 P2-2: nicht still "noch keine Sicherung" */
        long long t = 0;
        for (int k = 0; k < in.n; k++) if (in.e[k].sn > 0 && in.e[k].s[0].zeit > t) t = in.e[k].s[0].zeit;
        if (t <= u->zeit) continue;   /* mehrere Ziele: die neueste Sicherung zählt */
        u->zeit = t; u->ort = z[i].ort; u->eintraege = in.n; u->fehlt = 0; u->pruefbar = 0;
        for (int k = 0; k < in.n; k++) {
            if (!kommt_zurueck(&in.e[k])) continue;   /* 1.9: nicht zurückholbar - fehlt nicht im Sinne der Startseite */
            if (strstr(in.e[k].schluessel, "/trophy/data/sce_trop")) continue;   /* Prüfung 699 P2-5: den Gesamtzähler wählt PS5 Cleanup selbst */
            sliste p = schluessel_pfade(SA, in.e[k].schluessel);
            bool da = false; si_datei d;
            for (int j = 0; j < p.n && !da; j++) da = stat_holen(a, p.e[j], &d) != 0;   /* P3-6: unklar gilt als da (nicht als fehlt) */
            if (p.n > 0) u->pruefbar++;
            if (p.n > 0 && !da) u->fehlt++;
        }
    }
    SAR = NULL; arena_frei(ta);
}

/* NEU 1.9 (da_Chris86 20.12.2026: "Wie kann der Nutzer die Sicherung löschen, wenn er sie nicht mehr braucht?" - Entscheidung: nur ganz):
 * die Sicherung DIESER PS5 auf allen Zielen löschen, nur nach "LÖSCHEN"; Sicherungen anderer Konsolen bleiben. */
static char BILDER_ORDNER[420];
void ablauf_sicherung_loeschen(ablauf *a)
{
    if (!KN->S) return;
    BILDER_ORDNER[0] = 0;   /* Prüfung 712 P3-9 */
    ablauf_ziel z[10]; int n = ablauf_sicherung_ziele(a, z, 10), da = 0;
    for (int i = 0; i < n; i++) if (z[i].hat_sicherung) da++;
    if (!da) { melden(a, T("Keine Sicherung", "No backup"), true, T("Auf keinem Laufwerk liegt eine Sicherung dieser PS5.", "There is no backup of this PS5 on any drive.")); return; }
    /* 1.9 (Konsolentest .102 20.12.2026 15:24): Frage mit zwei Knöpfen - eine Texteingabe gibt es am Fernseher nur bei "Alles bereinigen" */
    bool ja = frage_wahl(a, T("Deine Sicherung dieser PS5 wird ganz gelöscht – alles, was PS5 Cleanup gesichert hat: Apps, Spielstände, Trophäen, Bilder und Videos. "
                              "Das lässt sich nicht rückgängig machen.",
                              "Your backup of this PS5 will be deleted completely – everything PS5 Cleanup backed up: apps, saves, trophies, captures. "
                              "This cannot be undone."),
                         T("Sicherung löschen?", "Delete backup?"), T("Abbrechen", "Cancel"), T("Sicherung löschen", "Delete backup"));
    if (!ja) { logz(a, TP("Sicherung löschen: abgebrochen - nichts gelöscht", "Delete backup: cancelled - nothing deleted")); return; }
    const char *fehler = NULL;
    for (int i = 0; i < n; i++) {
        if (!z[i].hat_sicherung) continue;
        const char *o = ablauf_sicherung_ordner(a, z[i].wurzel);
        antwort r = bef(a, BEF_SICHERUNG_WEG, o);
        logz(a, VERB(AR, TP("Sicherung löschen: ", "Delete backup: "), o, " -> ", r.text ? r.text : "-"));
        if (r.code != 200 && !fehler) fehler = r.text ? r.text : "-";
    }
    if (fehler) melden(a, T("Sicherung nicht ganz gelöscht", "Backup not fully deleted"), false,
                       VERB(AR, T("Ein Teil ließ sich nicht löschen (", "Part of it could not be deleted ("), fehler,
                            T("). Am PC lässt sich der Ordner PS5-Cleanup-Sicherung auf dem Laufwerk löschen.", "). On a PC, the folder PS5-Cleanup-Sicherung on the drive can be deleted.")));
    else melden(a, T("Sicherung gelöscht", "Backup deleted"), true, T("Deine Sicherung dieser PS5 ist gelöscht. Du kannst jederzeit neu sichern.", "Your backup of this PS5 is deleted. You can back up again at any time."));
}

static int pfad_vgl(const void *x, const void *y) { return strcmp(((const si_datei *)x)->pfad, ((const si_datei *)y)->pfad); }

static bool ist_archiv(const si_stand *s);   /* weiter unten */
/* PKG-App: app.pkg aus der Sicherung über Sonys Installer; wartet, bis Sony die App führt und app.pkg vollständig da ist */
static bool weiter_fn(long long n); static void wach(void);
static bool app_installieren(ablauf *a, const char *ordner, const si_stand *s, const si_datei *d, char kennung[10])
{
    const char *q = VERB(AR, ordner, "/", s->ablage, d->pfad);
    if (ist_archiv(s)) {   /* 1.9: Sonys Installer braucht eine echte Datei - aus dem Archiv holen (wird danach gelöscht) */
        /* Prüfung 710 P1-1: PKG-INSTALL nimmt nur ".../<Kennung>/app.pkg" - darum in einen Ordner mit der Kennung */
        bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/staende/laeuft_pkg"));
        q = VERB(AR, ordner, "/staende/laeuft_pkg/", kennung, "/app.pkg");
        zugriff_sicherung_weiter = weiter_fn;   /* Fortschritt, Abbrechen und Wachhalten auch beim Holen (große Apps) */
        antwort rh = bef(a, BEF_ARCHIV_HOLEN, zs3(AR, a_fmt(AR, "%s/%s?ps5c@%lld:%lld", ordner, s->ablage, d->versatz, d->groesse), q, d->sha256));
        zugriff_sicherung_weiter = NULL;
        if (rh.code != 200) { logz(a, VERB(AR, TP("   App nicht installiert: ", "   app not installed: "), kennung, " (", rh.text, ")")); return false; }
    }
    antwort r = bef(a, BEF_PKG_INSTALL, zs2(AR, q, kennung));
    if (r.code != 200) { logz(a, VERB(AR, TP("   App nicht installiert: ", "   app not installed: "), kennung, " (", r.text, ")")); return false; }
    if (!strncmp(r.text, "200 0", 5)) return true;   /* schon installiert */
    if (KN->simulation) return true;
    long long grenze = 120 + d->groesse / (20LL * 1024 * 1024);   /* Sekunden: 2 min + 20 MB/s */
    for (long long t = 0; t < grenze && !KN->abbruch; t += 2) {
        struct timespec w = { 2, 0 }; nanosleep(&w, NULL);
        wach();   /* Prüfung 710 P1-1: auch beim Warten auf Sonys Installer */
        si_datei jetzt;
        /* 1.9 (Konsolentest .102 21.12.2026, Apollo APOL00004): Sony legt eine PS4-App je nach Einstellung auch auf den erweiterten
         * Speicher oder die M.2 - dort gilt sie genauso als installiert */
        bool da = stat_holen(a, d->pfad, &jetzt) == 1 && jetzt.groesse == d->groesse;
        if (!da && beginnt(d->pfad, "/user/app/")) da = (stat_holen(a, VERB(AR, USB_ERW, d->pfad), &jetzt) == 1 && jetzt.groesse == d->groesse)
                                                     || (stat_holen(a, VERB(AR, M2, d->pfad), &jetzt) == 1 && jetzt.groesse == d->groesse);
        if (da && bef(a, BEF_EINGETRAGEN_FRAGE, kennung).code == 200) return true;
        stand(a, a_fmt(AR, T("App wird installiert: %s (%lld s)", "Installing app: %s (%lld s)"), kennung, t), ABLAUF_BALKEN_GLEICH);
    }
    logz(a, VERB(AR, TP("   Installation nicht fertig geworden: ", "   installation did not finish: "), kennung));
    return false;
}

static bool trophae_pfad(const char *p, char konto[9]);
/* 1 = etwas zurückgeholt, 2 = alles war schon da (vorhandene Trophäen-Dateien bleiben, Prüfung 700 P2-3), 0 = Fehler.
 * ohne_ps4tr: Konten, deren Gesamtzähler fehlt - dort kommt der PS4-Eintrag erst mit dem Gesamtzähler (SITE PS4TR-ZAEHLER) */
/* 1.9: wo eine Datei in der Sicherung liegt - im Archiv des Stands ("…X.tar?ps5c@versatz:größe") oder (ältere Sicherungen) als eigene Datei */
static bool ist_archiv(const si_stand *s) { size_t l = s->ablage ? strlen(s->ablage) : 0; return l > 4 && !strcmp(s->ablage + l - 4, ".tar"); }
static const char *quelle_pfad(arena *ar, const char *ordner, const si_stand *s, const si_datei *d)
{
    return ist_archiv(s) ? a_fmt(ar, "%s/%s?ps5c@%lld:%lld", ordner, s->ablage, d->versatz, d->groesse) : VERB(ar, ordner, "/", s->ablage, d->pfad);
}
static const si_stand *rueck_stand(const ablauf_rueck *z) { int k = z->stand > 0 && z->stand < z->e->sn ? z->stand : 0; return &z->e->s[k]; }   /* 1.9: neuester oder der davor */
static sliste TEIL_LISTE;   /* NEU 1.9 (Prüfung 720 P2): Spielstände, die Sonys Liste nur teilweise führt (Namen, je Zurückholen) */
static sliste KACHEL_SPAETER;   /* NEU 1.9 (20.12.2026): Kacheln, die Sony beim Zurückholen nicht übernommen hat (Namen) */
/* Prüfung 717 P3-1: hat eintrag_zurueck schon etwas auf die Konsole geschrieben (Datei, Ordner, App)? Nur dann ist ein Fehlschlag "halb" */
static bool ZU_BEGONNEN;
static int eintrag_zurueck(ablauf *a, const ablauf_rueck *z, int *uebersprungen, int *trophae_da, const sliste *ohne_ps4tr)
{
    const si_stand *s = rueck_stand(z);
    si_datei *d = a_hole(AR, sizeof(si_datei) * (size_t)(s->dn ? s->dn : 1));
    memcpy(d, s->d, sizeof(si_datei) * (size_t)s->dn);
    qsort(d, (size_t)s->dn, sizeof *d, pfad_vgl);   /* Ordner vor ihrem Inhalt */
    /* NEU 1.9 (20.12.2026): App aus Sonys Installer (app.pkg) oder Tool-Kachel (nur sce_sys u. ä. - wird danach bei Sony eingetragen) */
    bool pkg_app = false; char kachel_id[10] = "";
    for (int i = 0; i < s->dn; i++) {
        const char *p = d[i].pfad;
        if (d[i].ordner || !beginnt(p, "/user/app/") || strlen(p) < 20 || p[19] != '/') continue;
        if (!strcmp(p + 19, "/app.pkg")) pkg_app = true;
        else if (!strcmp(p + 19, "/sce_sys/param.json")) { memcpy(kachel_id, p + 10, 9); kachel_id[9] = 0; }
    }
    bool ok = true, pkg_versucht = false; int geschrieben = 0, schon_da = 0;   /* Prüfung 718 P2-1: pkg_versucht */
    long long zt_eintrag = jetzt_ms();
    /* 1. App über Sonys Installer (die Dateien unter /user/app legt Sony selbst an) */
    for (int i = 0; i < s->dn && ok; i++) {
        char k[10] = "";
        if (d[i].ordner || !beginnt(d[i].pfad, "/user/app/") || strlen(d[i].pfad) != 10 + 9 + 8 || strcmp(d[i].pfad + 19, "/app.pkg")) continue;
        memcpy(k, d[i].pfad + 10, 9);
        pkg_versucht = true;   /* Prüfung 718 P2-1: Sonys Installer kann schon angefangen haben */
        ok = app_installieren(a, z->ordner, s, &d[i], k);
        bef(a, BEF_SICHERUNG_WEG, VERB(AR, z->ordner, "/staende/laeuft_pkg"));   /* 1.9: die aus dem Archiv geholte Kopie (Prüfung 710 P1-1: Ordner) */
        if (ok && ist_archiv(s)) WEITER.basis += d[i].groesse;   /* Prüfung 711 P3-4: kein Rücksprung der Anzeige bei der nächsten Datei */
        if (ok) geschrieben++;
    }
    /* 2. Ordner und Dateien */
    arena *ea = arena_neu();   /* Prüfung 707 P2-1: Befehle und Antworten dieses Eintrags - danach frei */
    bool *spaet = a_hole(AR, (size_t)(s->dn ? s->dn : 1)); memset(spaet, 0, (size_t)(s->dn ? s->dn : 1));   /* Prüfung 705 P2-2 */
    int i2 = 0;
    for (int i = 0; i < s->dn && ok && !KN->abbruch && !speicher_halt(a); i++, i2 = i) {
        if (!zugriff_sicherung_zurueck_ok(d[i].pfad) || (pkg_app && beginnt(d[i].pfad, "/user/app/"))) { if (!beginnt(d[i].pfad, "/user/app/")) (*uebersprungen)++; continue; }   /* App von Sony: deren Dateien legt der Installer an */
        { char k[9]; si_datei da;   /* Prüfung 699 P1/P3: vorhandene Trophäen-Dateien nie überschreiben - nur ergänzen */
          if (!d[i].ordner && trophae_pfad(d[i].pfad, k) && stat_holen(a, d[i].pfad, &da) != 0) { (*trophae_da)++; schon_da++; continue; } }   /* P3-6: auch bei Lesefehler nicht ueberschreiben */
        antwort r;
        arena *fa = arena_neu();   /* Prüfung 708 P3-1: je Datei frei */
        if (d[i].ordner) { r = bef_in(a, fa, BEF_ZURUECK_ORDNER, zs2(fa, d[i].pfad, a_fmt(fa, "%o %u %u", d[i].modus, d[i].uid, d[i].gid)));
                           if (r.code == 200 && r.text && strstr(r.text, "spaeter")) spaet[i] = true; }
        else { zugriff_sicherung_weiter = weiter_fn;   /* 1.9: Fortschritt/Abbrechen mitten in der Datei */
               r = bef_in(a, fa, BEF_ZURUECK_DATEI, zs3(fa, quelle_pfad(fa, z->ordner, s, &d[i]), d[i].pfad,
                                                  a_fmt(fa, "%o %u %u %lld %s", d[i].modus, d[i].uid, d[i].gid, d[i].zeit, d[i].sha256)));
               zugriff_sicherung_weiter = NULL;
               if (r.code == 200) { geschrieben++; WEITER.basis += d[i].groesse; } }
        if (r.code != 200) { if (!KN->abbruch) logz(a, VERB(AR, TP("   nicht zurückgeholt: ", "   not restored: "), d[i].pfad, " (", r.text, ")")); ok = false; }
        arena_frei(fa);
    }
    if (ok && i2 < s->dn && KN->abbruch) {   /* Prüfung 706 P2-3: mitten im Eintrag angehalten - nicht "zurückgeholt", keine Sony-Zeilen */
        ok = false;
        logz(a, VERB(AR, TP("   angehalten, nicht vollständig zurückgeholt: ", "   stopped, not completely restored: "), z->e->text ? z->e->text : ""));   /* Prüfung 707 P3-1 */
    }
    /* Prüfung 705 P2-2: private Ordner bekommen erst jetzt Besitzer und Rechte - von innen nach außen, auch nach einem Fehler (sonst käme die
     * App selbst nicht mehr hinein) */
    for (int i = s->dn - 1; i >= 0; i--) {
        if (!spaet[i]) continue;
        antwort r = bef_in(a, ea, BEF_ZURUECK_RECHTE, zs2(ea, d[i].pfad, a_fmt(ea, "%o %u %u", d[i].modus, d[i].uid, d[i].gid)));
        if (r.code != 200) { logz(a, VERB(AR, TP("   Rechte nicht gesetzt: ", "   permissions not set: "), d[i].pfad, " (", r.text ? r.text : "", ")")); ok = false; }
    }
    arena_frei(ea);
    /* 3. Sonys Listen (Spielstände, Aufnahmen) und PS4-Trophäen - erst, wenn die Dateien da sind */
    cJSON *w = ok && s->zeilen ? cJSON_Parse(s->zeilen) : NULL;
    const cJSON *o;
    if (w) cJSON_ArrayForEach(o, w) {
        const cJSON *art = cJSON_GetObjectItemCaseSensitive(o, "art");
        if (!cJSON_IsString(art)) continue;
        antwort r;
        if (!strcmp(art->valuestring, "ps4tr")) {
            const cJSON *or = cJSON_GetObjectItemCaseSensitive(o, "ordner"), *ei = cJSON_GetObjectItemCaseSensitive(o, "eintrag");
            if (!cJSON_IsString(or) || !cJSON_IsString(ei)) continue;
            char k2[9], np[13];
            if (ohne_ps4tr && zugriff_ps4tr_pfad(or->valuestring, k2, np) && h_hat(ohne_ps4tr, k2)) continue;   /* kommt mit dem Gesamtzähler */
            r = bef(a, BEF_PS4TR_EIN, zs2(AR, or->valuestring, ei->valuestring));
            if (r.code == 200 && r.text && strncmp(r.text, "200 0", 5) != 0) geschrieben++;
        } else {
            const cJSON *db = cJSON_GetObjectItemCaseSensitive(o, "db"), *sl = cJSON_GetObjectItemCaseSensitive(o, "schluessel"), *sq = cJSON_GetObjectItemCaseSensitive(o, "sql");
            if (!cJSON_IsString(db) || !cJSON_IsString(sl) || !cJSON_IsString(sq)) continue;
            char t[2] = { ZS_TRENNER, 0 };
            r = bef(a, BEF_DB_EINTRAGEN, VERB(AR, art->valuestring, t, db->valuestring, t, sl->valuestring, t, sq->valuestring));
        }
        if (r.code != 200) { logz(a, VERB(AR, TP("   Eintrag in Sonys Liste fehlt: ", "   entry in Sony's list missing: "), z->e->text ? z->e->text : "", " (", r.text, ")")); ok = false; }
        else if (r.text && !strncmp(r.text, "200 0 TEIL ", 11))   /* NEU 1.9 (Prüfung 719 P2-4): Dateien zurück, Sonys Liste nur teilweise */
            { logz(a, VERB(AR, TP("   Hinweis: ", "   Note: "), z->e->text ? z->e->text : "", " – ", r.text + 11));
              const char *nm = z->e->block && z->e->block[0] ? z->e->block : z->e->text ? z->e->text : "";
              if (nm[0] && !h_hat(&TEIL_LISTE, nm)) sl_add(AR, &TEIL_LISTE, a_kopie(AR, nm)); }
    }
    if (w) cJSON_Delete(w);
    /* 4. NEU 1.9 (da_Chris86 20.12.2026): Tool-Kachel - ihre Dateien sind zurück, jetzt bei Sony eintragen. Übernimmt Sony sie nicht, kommt sie
     *    wieder, sobald das Programm startet (es trägt sie selbst ein) - das sagt die Schlussmeldung mit Namen */
    if (ok && !pkg_app && kachel_id[0] && !KN->simulation) {
        antwort r = bef(a, BEF_KACHEL_EINTRAGEN, kachel_id);
        if (r.code == 200) { if (r.text && strncmp(r.text, "200 0", 5) != 0) geschrieben++; }
        else {
            const char *nm = z->e->block && z->e->block[0] ? z->e->block : z->e->text ? z->e->text : kachel_id;
            logz(a, VERB(AR, TP("   Kachel nicht eingetragen: ", "   tile not added: "), nm, " (", r.text ? r.text : "", ")"));
            if (!h_hat(&KACHEL_SPAETER, nm)) sl_add(AR, &KACHEL_SPAETER, a_kopie(AR, nm));
        }
    }
    /* 1.9 (20.12.2026): die Dateien werden einzeln nicht mehr gleich auf die Platte gezwungen (je Datei rund 10 ms) - einmal hier, bevor die
     * Merkdatei zum nächsten Eintrag weitergeht. Ein Neustart davor: dieser Eintrag steht noch in der Merkdatei und kommt komplett neu */
    if (!KN->simulation) {
        antwort r = bef(a, BEF_SICHERUNG_SYNC, "");
        long long zn, zp, zk, za, zs;   /* 1.9 (20.12.2026): wo bleibt die Zeit? - nur Zahlen, fürs Protokoll */
        if (r.code == 200 && r.text && sscanf(r.text, "200 ok %lld %lld %lld %lld %lld", &zn, &zp, &zk, &za, &zs) == 5 && zn > 0)
            logz(a, a_fmt(AR, "   Zeiten: %lld Dateien in %.1f s (Pruefen %.1f s, Kopieren %.1f s, Ablegen %.1f s, Sync %.1f s)",
                          zn, (jetzt_ms() - zt_eintrag) / 1000.0, zp / 1000.0, zk / 1000.0, za / 1000.0, zs / 1000.0));
    }
    ZU_BEGONNEN = geschrieben > 0 || i2 > 0 || pkg_versucht;
    if (!ok) return 0;
    return geschrieben == 0 && schon_da > 0 ? 2 : 1;
}

/* NEU 1.9 (19.12.2026): Gesamtzähler der PS4-Trophäen eines Kontos? (/user/home/<8 hex>/trophy/data/sce_trop) */
static bool ps4_zaehler_pfad(const char *p, char konto[9])
{
    static const char w[] = "/trophy/data/sce_trop";
    if (!p || strncmp(p, "/user/home/", 11) != 0 || strlen(p) != 11 + 8 + sizeof w - 1 || strcmp(p + 19, w) != 0) return false;
    memcpy(konto, p + 11, 8); konto[8] = 0;
    return true;
}
static bool ps4_zaehler_von(ablauf *a, const ablauf_rueck *z, char konto[9])
{
    sliste p = schluessel_pfade(AR, z->e->schluessel);
    for (int j = 0; j < p.n; j++) if (ps4_zaehler_pfad(p.e[j], konto)) return true;
    return false;
}
/* NEU 1.9 (Prüfung 699 P1/P3): Trophäen-Dateien - auf der PS5 vorhandene werden nie überschrieben (eingehängte Abbilder, Absturz
 * 19.12.2026 08:31 auf der .102), nur fehlende kommen zurück; konto = Konto des Pfads (leer bei den Listen ohne Konto) */
static bool trophae_pfad(const char *p, char konto[9])
{
    konto[0] = 0;
    if (beginnt(p, "/user/trophy/conf/") || beginnt(p, "/user/trophy2/nobackup/conf/") || beginnt(p, "/user/np_uds/nobackup/conf/")) return true;
    if (!beginnt(p, "/user/home/") || strlen(p) < 11 + 8 + 1 || p[19] != '/') return false;
    if (!beginnt(p + 19, "/trophy/data/") && !beginnt(p + 19, "/trophy2/")) return false;
    memcpy(konto, p + 11, 8); konto[8] = 0;
    return true;
}
/* Listen-Nummer (NPWRxxxxx_xx) eines Fortschritts von PS4 (trophy/data) oder PS5 (trophy2/nobackup/data) */
static const char *trophae_npwr(ablauf *a, const char *p)
{
    htreffer m = h_mt(AR, p, "^/user/home/[0-9a-f]{8}/(?:trophy/data|trophy2/nobackup/data)/(NPWR\\d{5}_\\d{2})(?:_BK)?(?:/|$)");
    return m.ok ? m.gr[1] : NULL;
}
/* NEU 1.9 (da_Chris86 19.12.2026 "ergänzen, nicht ersetzen", Prüfung 699): vor dem Zurückholen
 *  - Fortschritt einer Trophäen-Liste und ihre Liste (Namen/Bilder) gehören zusammen: fehlt die Liste, kommt sie mit (P3-8)
 *  - den Gesamtzähler der PS4-Trophäen wählt PS5 Cleanup selbst: ist er da, bleibt er immer; fehlt er, kommt er mit, sobald ein
 *    PS4-Spiel dieses Kontos zurückkommt oder sein Fortschritt schon da ist (P2-5), und wird danach gekürzt (zk = diese Konten) */
static sliste LEER_KONTEN;   /* Prüfung 727 P2-1: Konten, deren Gesamtzähler leer war (von der PS5 angelegt) - dort bleibt sein Ordner beim Rückweg */
static sliste OHNE_LISTE;   /* Prüfung 712 P3-7: PS5-Fortschritt, der ohne seine Liste nicht zurückkommt (je Zurückholen, nur im Arbeitsfaden) */
static void zurueck_vorbereiten(ablauf *a, ablauf_rueck *z, int n, sliste *zk)
{
    if (zk) LEER_KONTEN = (sliste){0};
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) {
            const char *np = trophae_npwr(a, p.e[j]);
            if (!np) continue;
            for (int m = 0; m < n; m++) {
                if (z[m].wahl || z[m].zustand != SI_FEHLT || !strstr(z[m].e->schluessel, VERB(AR, "/conf/", np))) continue;
                z[m].wahl = true;
                logz(a, VERB(AR, TP("   kommt mit (gehört zum Fortschritt): ", "   comes along (belongs to the progress): "), z[m].e->text ? z[m].e->text : z[m].e->schluessel));
            }
        }
    }
    /* NEU 1.9 (.102 20.12.2026): PS5-Fortschritt ohne seine Liste (/user/trophy2/nobackup/conf/<NPWR>) -> die PS5 zeigt gar keine Trophäen
     * mehr ("Laden nicht möglich"). Ist die Liste weder auf der PS5 noch in diesem Zurückholen, bleibt dieser Fortschritt in der Sicherung. */
    if (!zk) { OHNE_LISTE = (sliste){0}; TEIL_LISTE = (sliste){0}; }   /* Prüfung 712 P3-7: auch in der Schlussmeldung "Nicht zurückgeholt" nennen; Prüfung 713 P3-2: nur die Vorschau
                                          * beginnt neu - beim Lauf selbst ist der Haken schon weg, der Eintrag stünde sonst nirgends */
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n && z[i].wahl; j++) {
            if (!strstr(p.e[j], "/trophy2/nobackup/data/")) continue;
            const char *np = trophae_npwr(a, p.e[j]);
            if (!np) continue;
            si_datei d; bool liste = stat_holen(a, VERB(AR, "/user/trophy2/nobackup/conf/", np), &d) != 0;   /* da oder unklar */
            for (int m = 0; m < n && !liste; m++) if (z[m].wahl && strstr(z[m].e->schluessel, VERB(AR, "/trophy2/nobackup/conf/", np))) liste = true;
            if (liste) continue;
            z[i].wahl = false;
            { const char *wer = z[i].e->block && z[i].e->block[0] ? z[i].e->block : z[i].e->text ? z[i].e->text : z[i].e->schluessel; bool da = false;
              for (int m = 0; m < OHNE_LISTE.n && !da; m++) da = !strcmp(OHNE_LISTE.e[m], wer);
              if (!da) sl_add(AR, &OHNE_LISTE, wer); }
            logz(a, VERB(AR, TP("   nicht zurückgeholt (die Trophäen-Liste dazu fehlt auf der PS5 und in der Sicherung - ohne sie zeigt die PS5 gar keine Trophäen mehr): ",
                                "   not restored (its trophy list is missing on the PS5 and in the backup - without it the PS5 shows no trophies at all): "), z[i].e->text ? z[i].e->text : z[i].e->schluessel));
        }
    }
    for (int i = 0; i < n; i++) {
        char k[9];
        if (!ps4_zaehler_von(a, &z[i], k)) continue;
        si_datei d;
        const char *zd = VERB(AR, "/user/home/", k, "/trophy/data/sce_trop");   /* P3-5: p4 bricht bei JEDER der drei Dateien ab -> "da" genauso erkennen */
        bool da = stat_holen(a, VERB(AR, zd, "/trophy.img"), &d) != 0 || stat_holen(a, VERB(AR, zd, "/trpsummary.dat"), &d) != 0 || stat_holen(a, VERB(AR, zd, "/sealedkey"), &d) != 0;
        bool spiel = false, spiel_w = false;
        for (int m = 0; m < n; m++) {
            if (m == i) continue;
            sliste q = schluessel_pfade(AR, z[m].e->schluessel);
            for (int t = 0; t < q.n; t++) {
                char k2[9], np[13];
                if (!zugriff_ps4tr_pfad(q.e[t], k2, np) || strcmp(k2, k)) continue;
                if (z[m].wahl) spiel_w = true;   /* Prüfung 727 P3-2: ein PS4-Spiel dieses Kontos kommt in diesem Lauf zurück */
                if (!spiel) spiel = z[m].wahl || stat_holen(a, VERB(AR, q.e[t], "/trophy.img"), &d) != 0;
            }
        }
        /* NEU 1.9 (da_Chris86 22.12.2026, .102): nach dem Löschen legt die PS5 selbst einen LEEREN Gesamtzähler an (ohne ein PS4-Spiel) -
         * in den lässt sich nichts eintragen. Beim echten Zurückholen (zk) gilt er wie "fehlt": der aus der Sicherung wird eingesetzt
         * (gekürzt auf die Spiele, die dann da sind). Nur fragen, wenn ein PS4-Spiel dieses Kontos zurückkommt (das Fragen öffnet ihn). */
        if (da && spiel_w && zk) {
            antwort rl = bef(a, BEF_PS4TR_LEER_FRAGE, k);
            if (rl.code == 200 && rl.text && !strncmp(rl.text, "200 1", 5)) {
                da = false;
                if (!h_hat(&LEER_KONTEN, k)) sl_add(AR, &LEER_KONTEN, a_kopie(AR, k));
                logz(a, TP("   Trophäen-Gesamtzähler auf der PS5 ist leer (die PS5 legt ihn nach dem Löschen selbst neu an) – der aus der Sicherung wird eingesetzt",
                           "   trophy totals on the PS5 are empty (the PS5 creates them itself after deleting) – the ones from the backup are put in place"));
            }
            else if (rl.code != 200)   /* Prüfung 727 P3-3: nie still */
                logz(a, VERB(AR, TP("   ob der Trophäen-Gesamtzähler leer ist, ließ sich nicht prüfen – er bleibt, wie er ist: ", "   whether the trophy totals are empty could not be checked – they stay as they are: "), rl.text ? rl.text : "-"));
        }
        if (da && z[i].wahl) logz(a, TP("   Trophäen-Gesamtzähler bleibt, wie er ist – PS4-Spiele werden in seine Liste eingetragen", "   trophy totals stay as they are – PS4 games are added to their list"));
        else if (!da && !spiel && z[i].wahl) logz(a, TP("   Trophäen-Gesamtzähler kommt nicht mit – es kommt kein PS4-Spiel dieses Kontos zurück (die PS5 legt ihn selbst an)", "   trophy totals are not restored – no PS4 game of this account comes back (the PS5 creates them itself)"));
        z[i].wahl = !da && spiel;
        if (z[i].wahl && zk && !h_hat(zk, k)) sl_add(AR, zk, a_kopie(AR, k));
    }
}

/* Prüfung 710 P2-1: die Merkdatei nennt nur den Eintrag, der gerade zurückgeholt wird - nur der kann halb geschrieben sein */
/* Prüfung 711 P3-1: dazu alle noch nicht erledigten Einträge aus einem früher unterbrochenen Zurückholen ("erneut") - sonst gingen sie bei einer
 * zweiten Unterbrechung verloren. P3-2: scheitert das Schreiben, bleibt MERK_ORDNER gesetzt - merk_ende räumt eine halbe Datei weg. */
static void merk_eintrag(ablauf *a, const ablauf_rueck *z, int n, int i, const bool *fertig, const sliste *halbe)
{
    if (!z[i].ordner) return;
    MERK_HALB = 0;
    snprintf(MERK_ORDNER, sizeof MERK_ORDNER, "%s", z[i].ordner);
    /* Prüfung 717 P2-1: früher Unterbrochenes bleibt vorgemerkt, auch wenn der Nutzer es diesmal abhakt (sonst ginge der Schutz verloren);
     * P3-1: der eigene Schlüssel nur, solange er nicht fertig ist (Schritt Gesamtzähler) */
    const char *t = "";   /* Prüfung 718 P3-3: in Listenreihenfolge wie merk_nach */
    for (int j = 0; j < n; j++)
        if (z[j].e && !fertig[j] && z[j].ordner && !strcmp(z[j].ordner, z[i].ordner) && (j == i || z[j].erneut || h_hat(halbe, z[j].e->schluessel))) {
            t = VERB(AR, t, z[j].e->schluessel, "\n");
            if (j == i || h_hat(halbe, z[j].e->schluessel)) MERK_HALB++;   /* 22.12.2026: der gerade laufende Eintrag zählt als dieser Lauf */
        }
    MERK_REST = t;
    if (!t[0]) { merk_weg(a, MERK_ORDNER, MERK_ZURUECK); MERK_DATEI = NULL; return; }   /* Prüfung 717 P3-1: nie eine leere Merkdatei */
    if (!merk_schreiben(a, MERK_ORDNER, MERK_ZURUECK, t)) { logz(a, TP("   Merkdatei nicht geschrieben", "   marker not written")); MERK_DATEI = NULL; }
    else MERK_DATEI = t;
}
/* Prüfung 716 P2-1: nach jedem Eintrag - was bliebe vorgemerkt, wenn der Lauf jetzt endet (früher unterbrochene und halb zurückgeholte) */
static void merk_nach(ablauf *a, const ablauf_rueck *z, int n, const bool *fertig, const sliste *halbe)
{
    const char *t = "";
    MERK_HALB = 0;
    for (int j = 0; j < n; j++)
        if (z[j].e && !fertig[j] && z[j].ordner && MERK_ORDNER[0] && !strcmp(z[j].ordner, MERK_ORDNER) && (z[j].erneut || h_hat(halbe, z[j].e->schluessel))) {
            t = VERB(AR, t, z[j].e->schluessel, "\n");
            if (h_hat(halbe, z[j].e->schluessel)) MERK_HALB++;
        }
    MERK_REST = t;
}
static void sf_zeile_fertig(int zeile, bool ok)   /* Prüfung 710 P3-4: auch der Trophäen-Gesamtzähler bekommt seinen Haken */
{
    SF_SETZ(if (SF_Z && zeile >= 0 && zeile < SF_ZN) SF_Z[zeile].zustand = ok ? 2 : 3; if (ok) SF.fertig_n++; else SF.fehler++);
}
static void wiederherstellen_lauf(ablauf *a, ablauf_rueck *z, int n);
/* NEU 1.9 (da_Chris86 23.12.2026: "PS5 Cleanup soll solche Fehler im Vorhinein im Protokoll speichern, um ihn zu beheben" - ein Fehler aus
 * einer Rückmeldung muss sich ohne Rückfrage nachstellen lassen): vor dem Zurückholen jede gewählte Zeile mit Schlüssel, Bereich, Zustand,
 * gewähltem Stand (Zeit), Zahl der Dateien und Ablage in der Sicherung. Nur das Protokoll, nie übersetzt. */
static void rueck_wahl_protokoll(ablauf *a, const ablauf_rueck *z, int n)
{
    static const char *const ZD[5] = { "-", "fehlt", "gleich", "neuer", "anders" }, *const ZE[5] = { "-", "missing", "same", "newer", "differs" };
    const char *ordner = NULL; int k = 0;
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl || !z[i].e) continue;
        if (!ordner && z[i].ordner) { ordner = z[i].ordner; logz(a, VERB(AR, TP("Zurückholen aus ", "Restoring from "), ordner)); }
        if (++k > 1000) { logz(a, TP("   … (weitere gewählte nicht aufgeführt)", "   … (more chosen entries not listed)")); break; }
        const si_eintrag *e = z[i].e; int s = z[i].stand > 0 && z[i].stand < e->sn ? z[i].stand : 0; const si_stand *st = e->sn > 0 ? &e->s[s] : NULL;
        int zu = z[i].zustand >= 0 && z[i].zustand <= 4 ? z[i].zustand : 0;
        logz(a, a_fmt(AR, TP("   gewählt: [Bereich %d] %s · %s%s · Stand %s%lld · %d Dateien · %s", "   chosen: [area %d] %s · %s%s · state %s%lld · %d files · %s"),
                      e->kat, e->schluessel, z[i].zustand == -1 ? TP("nicht lesbar", "not readable") : TP(ZD[zu], ZE[zu]), z[i].erneut ? TP(" (vorgemerkt)", " (pending)") : "",
                      s ? TP("davor ", "previous ") : "", st ? st->zeit : 0LL, st ? st->dn : 0, st && st->ablage ? st->ablage : "-"));
    }
}
void ablauf_wiederherstellen(ablauf *a, ablauf_rueck *z, int n)
{
    MERK_ORDNER[0] = 0; MERK_NAME = MERK_ZURUECK;
    KACHEL_SPAETER = (sliste){0}; TEIL_LISTE = (sliste){0};   /* Prüfung 721 P2: TEIL_LISTE füllt erst eintrag_zurueck in diesem Lauf */
    wiederherstellen_lauf(a, z, n);
    merk_ende(a);   /* zu Ende gekommen (auch abgebrochen) */
    sf_ende();
}
static void wiederherstellen_lauf(ablauf *a, ablauf_rueck *z, int n)
{
    a->sicher_still = false; a->neustart_wunsch = false;   /* Prüfung 712 P3-4 */
    ablauf_hintergrund_anhalten(a);
    KN->abbruch = false; BREMSE_GRUND[0] = 0;   /* NEU 1.9: wie beim Sichern */
    /* NEU 1.9 (da_Chris86 19.12.2026: "ergänzen, nicht ersetzen"): den Gesamtzähler der PS4-Trophäen wählt PS5 Cleanup selbst. Ist er auf
     * der PS5, bleibt er immer, wie er ist - zurückgeholte PS4-Spiele werden nur in seine Liste eingetragen (sonst fielen beim zweiten
     * Zurückholen die Spiele vom ersten Mal wieder heraus). Fehlt er (nach "Alles bereinigen"), kommt er nur mit, wenn ein PS4-Spiel
     * dieses Kontos zurückkommt, und wird danach auf die Spiele gekürzt, deren Fortschritt wirklich da ist. */
    sliste zk = {0};
    zurueck_vorbereiten(a, z, n, &zk);
    rueck_wahl_protokoll(a, z, n);   /* Prüfung 732 (A): nach dem Vorbereiten - samt dem, was PS5 Cleanup selbst dazunimmt */
    int gew = 0;
    for (int i = 0; i < n; i++) if (z[i].wahl) gew++;
    /* Prüfung 699 P1: sind die Trophäen eines betroffenen Kontos gerade geöffnet, wird gar nichts zurückgeholt */
    sliste tk = {0};
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) { char k[9]; if (trophae_pfad(p.e[j], k) && k[0] && !h_hat(&tk, k)) sl_add(AR, &tk, a_kopie(AR, k)); }
    }
    for (int q = 0; q < tk.n; q++) {
        antwort r = bef(a, BEF_PS4TR_FREI_FRAGE, tk.e[q]);
        if (r.code == 200) continue;
        logz(a, VERB(AR, TP("Zurückholen nicht begonnen – Trophäen: ", "Restore not started – trophies: "), r.text ? r.text : ""));
        bool offen = r.text && (strstr(r.text, "geöffnet") || strstr(r.text, "open right now"));
        melden(a, offen ? T("Trophäen sind gerade geöffnet", "Trophies are open right now") : T("Trophäen lassen sich gerade nicht prüfen", "Trophies cannot be checked right now"), false,
               offen ? T("Bitte das Trophäen-Menü bzw. das PS4-Spiel schließen und dann noch einmal zurückholen.\nEs wurde nichts verändert.",
                         "Please close the trophy menu or the PS4 game and then restore again.\nNothing was changed.")
                     : T("Ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen. Bitte die PS5 einmal neu starten und dann noch einmal zurückholen.\nEs wurde nichts verändert.",
                         "Whether the trophies are open could not be checked. Please restart the PS5 once and then restore again.\nNothing was changed."));
        return;
    }
    if (gew == 0) { melden(a, T("Nichts gewählt", "Nothing selected"), true, T("Es wurde nichts zurückgeholt.", "Nothing was restored.")); return; }
    int ok_n = 0, fehler_n = 0, da_n = 0, ueb = 0, nr = 0, tro_da = 0;
    nicht_liste nicht = {0};
    for (int i = 0; i < OHNE_LISTE.n; i++) nicht_dazu(a, &nicht, OHNE_LISTE.e[i], T("Trophäen-Liste fehlt", "trophy list missing"));   /* Prüfung 712 P3-7 */
    long long r_ges = 0, r_fertig = 0;   /* NEU 1.9 (UI 19.12.2026): Größe der gewählten Einträge (letzter Stand) für den Fortschritt */
    for (int i = 0; i < n; i++) if (z[i].wahl && z[i].e->sn > 0) { const si_stand *s = rueck_stand(&z[i]); for (int t = 0; t < s->dn; t++) if (!s->d[t].ordner) r_ges += s->d[t].groesse; }
    /* 1.9: Fortschritt für die Seite und Merkdatei (Schlüssel der angehakten Einträge) - ein Neustart mittendrin wird beim nächsten Mal erkannt */
    int *sfi = a_hole(AR, sizeof(int) * (size_t)(n ? n : 1));
    bool *fertig = a_hole(AR, sizeof(bool) * (size_t)(n ? n : 1)); memset(fertig, 0, sizeof(bool) * (size_t)(n ? n : 1));   /* Prüfung 711 P3-1 */
    sliste halbe = {0};   /* Prüfung 716 P2-1: angefangen, aber nicht fertig zurückgeholt */
    for (int i = 0; i < n; i++) { char k[9]; if (z[i].erneut && !z[i].wahl && ps4_zaehler_von(a, &z[i], k)) fertig[i] = true; }   /* Prüfung 718 P3-1: Gesamtzähler da */
    {   sliste ow = {0};   /* Prüfung 711 P3-3: Zwischenablagen eines abgestürzten Laufs weg, unabhängig von der Merkdatei */
        for (int i = 0; i < n; i++) if (z[i].wahl && z[i].ordner && !h_hat(&ow, z[i].ordner)) {
            sl_add(AR, &ow, z[i].ordner);
            bef(a, BEF_SICHERUNG_WEG, VERB(AR, z[i].ordner, "/staende/laeuft_pkg")); bef(a, BEF_SICHERUNG_WEG, VERB(AR, z[i].ordner, "/staende/laeuft_zaehler"));
        } }
    {   ablauf_si_zeile *sz = calloc((size_t)gew, sizeof *sz); int k = 0;
        for (int i = 0; i < n; i++) {
            sfi[i] = -1;
            if (!z[i].wahl) continue;
            if (!sz) continue;
            sfi[i] = k;
            snprintf(sz[k].name, sizeof sz[k].name, "%s", z[i].e->text ? z[i].e->text : "");
            kennung_aus(z[i].e->schluessel, sz[k].kennung);
            const si_stand *s = rueck_stand(&z[i]); for (int t = 0; t < s->dn; t++) if (!s->d[t].ordner) { sz[k].bytes += s->d[t].groesse; sz[k].dateien++; }
            k++;
        }
        sf_beginn(2, -1, 0); sf_zeilen(sz, k);
        SF_SETZ(SF.phase = 1; SF.n = gew; SF.ges = r_ges);
    }
    a->abbrechbar = true;
    /* Prüfung 700 P2-1: PS4-Fortschritt, der in diesem Lauf NEU entsteht (vorher fehlte), je Konto mit fehlendem Gesamtzähler - scheitert
     * der Gesamtzähler, gehen genau diese Ordner wieder weg (nie etwas, das vorher da war). Sonst bliebe "Fortschritt da, Gesamtzähler
     * weg" (doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md Zustand D: Übersicht "Fehler"). */
    bool *neu_fs = a_hole(AR, sizeof(bool) * (size_t)(n ? n : 1));
    for (int i = 0; i < n; i++) {
        neu_fs[i] = false;
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) {
            char k2[9], np[13]; si_datei d;
            if (zugriff_ps4tr_pfad(p.e[j], k2, np) && h_hat(&zk, k2) && stat_holen(a, VERB(AR, p.e[j], "/trophy.img"), &d) == 0) neu_fs[i] = true;   /* P3-6: nur sicher fehlend */
        }
    }
    /* 1. alles außer dem Gesamtzähler - Prüfung 712 P2-2: in zwei Durchgängen, die Trophäen-Listen zuerst; PS5-Fortschritt nur, wenn seine
     *    Liste danach wirklich auf der PS5 ist (sonst zeigt die PS5 gar keine Trophäen mehr, Befund .102 20.12.2026) */
    for (int durch = 0; durch < 2; durch++)
    for (int i = 0; i < n && !KN->abbruch; i++) {
        char k[9];
        if (!z[i].wahl || ps4_zaehler_von(a, &z[i], k)) continue;
        if ((durch == 0) != (strstr(z[i].e->schluessel, "/conf/NPWR") != NULL)) continue;
        if (durch == 1) {
            const char *ohne = NULL; sliste pp = schluessel_pfade(AR, z[i].e->schluessel);
            for (int j = 0; j < pp.n && !ohne; j++) {
                if (!strstr(pp.e[j], "/trophy2/nobackup/data/")) continue;
                const char *np = trophae_npwr(a, pp.e[j]); si_datei dl;
                if (np && stat_holen(a, VERB(AR, "/user/trophy2/nobackup/conf/", np), &dl) == 0) ohne = np;
            }
            if (ohne) {
                fehler_n++; nr++;
                logz(a, VERB(AR, TP("   nicht zurückgeholt (die Trophäen-Liste dazu ist nicht auf der PS5 - ohne sie zeigt die PS5 gar keine Trophäen mehr): ",
                                    "   not restored (its trophy list is not on the PS5 - without it the PS5 shows no trophies at all): "), z[i].e->text ? z[i].e->text : ""));
                nicht_dazu(a, &nicht, z[i].e->block && z[i].e->block[0] ? z[i].e->block : z[i].e->text, T("Trophäen-Liste fehlt", "trophy list missing"));
                SF_SETZ(if (SF_Z && sfi[i] >= 0 && sfi[i] < SF_ZN) SF_Z[sfi[i]].zustand = 3; SF.fehler++);
                continue;
            }
        }
        WEITER.a = a; WEITER.i = nr; WEITER.n = gew; WEITER.basis = r_fertig; WEITER.ges = r_ges; WEITER.name = z[i].e->text; WEITER.t = 0; WEITER.e_start = r_fertig;
        long long e_b = 0; int e_dn = 0; { const si_stand *s = rueck_stand(&z[i]); for (int t = 0; t < s->dn; t++) if (!s->d[t].ordner) { e_b += s->d[t].groesse; e_dn++; } }
        SF_SETZ(SF.i = sfi[i] >= 0 ? sfi[i] : nr; if (SF_Z && sfi[i] >= 0 && sfi[i] < SF_ZN) SF_Z[sfi[i]].zustand = 1; SF.e_ges = e_b; SF.e_fertig = 0; SF.fertig = r_fertig; SF.e_dn = e_dn; SF.e_df = -1);   /* P3-4 */
        merk_eintrag(a, z, n, i, fertig, &halbe);   /* Prüfung 710 P2-1 / 711 P3-1 */
        wach();
        { arena *ta = arena_neu(); zahl_stand(a, ta, nr++, gew, r_fertig, r_ges, z[i].e->text); arena_frei(ta); }
        ZU_BEGONNEN = true;   /* vorsichtig: kommt eintrag_zurueck nicht bis zum Ende, gilt der Eintrag als angefangen */
        int e = eintrag_zurueck(a, &z[i], &ueb, &tro_da, &zk);
        r_fertig += e_b;
        SF_SETZ(SF.fertig = r_fertig; if (SF_Z && sfi[i] >= 0 && sfi[i] < SF_ZN) SF_Z[sfi[i]].zustand = e == 1 || e == 2 ? 2 : 3; if (e == 1 || e == 2) SF.fertig_n++; else SF.fehler++);
        if (e == 1 || e == 2) fertig[i] = true;
        else if (ZU_BEGONNEN && !h_hat(&halbe, z[i].e->schluessel)) sl_add(AR, &halbe, z[i].e->schluessel);   /* Prüfung 716 P2-1, 717 P3-1 */
        merk_nach(a, z, n, fertig, &halbe);
        if (e == 1) { ok_n++; logz(a, VERB(AR, TP("   zurückgeholt: ", "   restored: "), z[i].e->text ? z[i].e->text : "")); }
        else if (e == 2) { da_n++; logz(a, VERB(AR, TP("   war schon da, bleibt: ", "   was already there, stays: "), z[i].e->text ? z[i].e->text : "")); }
        else { fehler_n++; if (!KN->abbruch) nicht_dazu(a, &nicht, z[i].e->block && z[i].e->block[0] ? z[i].e->block : z[i].e->text, T("siehe Protokoll", "see log")); }
    }
    /* 2. fehlender Gesamtzähler je Konto: aus der Sicherung, gekürzt auf die Spiele, deren Fortschritt UND Liste jetzt da sind, ohne
     *    Überschreiben eingesetzt (SITE PS4TR-ZAEHLER). Scheitert das, kommt der in diesem Lauf neu angelegte PS4-Fortschritt wieder weg. */
    for (int q = 0; q < zk.n; q++) {
        int zi = -1; char k[9];
        for (int i = 0; i < n && zi < 0; i++) if (z[i].wahl && ps4_zaehler_von(a, &z[i], k) && !strcmp(k, zk.e[q])) zi = i;
        if (zi < 0) continue;
        const char *zo = VERB(AR, "/user/home/", zk.e[q], "/trophy/data/sce_trop");
        { arena *ta = arena_neu(); zahl_stand(a, ta, nr++, gew, r_fertig, r_ges, z[zi].e->text); arena_frei(ta); }
        SF_SETZ(if (sfi[zi] >= 0) SF.i = sfi[zi]; if (SF_Z && sfi[zi] >= 0 && sfi[zi] < SF_ZN) SF_Z[sfi[zi]].zustand = 1);   /* P3-4 */
        merk_eintrag(a, z, n, zi, fertig, &halbe);
        if (KN->simulation) { sf_zeile_fertig(sfi[zi], true); ok_n++; logz(a, TP("   Trophäen-Gesamtzähler würde zurückgeholt, gekürzt auf die zurückgeholten PS4-Spiele", "   trophy totals would be restored, shortened to the restored PS4 games")); continue; }
        si_datei d;
        sliste beh = {0};
        for (int i = 0; i < n; i++) {
            sliste p = schluessel_pfade(AR, z[i].e->schluessel);
            for (int j = 0; j < p.n; j++) {
                char k2[9], np[13];
                if (!zugriff_ps4tr_pfad(p.e[j], k2, np) || strcmp(k2, zk.e[q]) || h_hat(&beh, np)) continue;
                if (stat_holen(a, VERB(AR, p.e[j], "/trophy.img"), &d) != 0 && stat_holen(a, VERB(AR, "/user/trophy/conf/", np), &d) != 0) sl_add(AR, &beh, a_kopie(AR, np));
            }
        }
        antwort r; memset(&r, 0, sizeof r);
        bool zo_fehl = false;   /* Prüfung 708 P3-2 */
        if (beh.n && !KN->abbruch) {
            const si_stand *s = &z[zi].e->s[0];
            const char *zo_rechte = NULL;   /* Prüfung 707 (Hinweis): auch dieser Ordner kann "Rechte spaeter" sein */
            for (int t = 0; t < s->dn; t++)   /* der Ordner mit den Rechten aus der Sicherung */
                if (s->d[t].ordner && !strcmp(s->d[t].pfad, zo)) {
                    antwort ro = bef(a, BEF_ZURUECK_ORDNER, zs2(AR, zo, a_fmt(AR, "%o %u %u", s->d[t].modus, s->d[t].uid, s->d[t].gid)));
                    if (ro.code == 200 && ro.text && strstr(ro.text, "spaeter")) zo_rechte = a_fmt(AR, "%o %u %u", s->d[t].modus, s->d[t].uid, s->d[t].gid);
                }
            const char *zq = VERB(AR, z[zi].ordner, "/", s->ablage, zo);
            if (ist_archiv(s)) {   /* 1.9: der Gesamtzähler liegt im Archiv - für Sonys Abgleich erst als Ordner holen (danach weg) */
                zq = VERB(AR, z[zi].ordner, "/staende/laeuft_zaehler", zo);
                bef(a, BEF_SICHERUNG_WEG, VERB(AR, z[zi].ordner, "/staende/laeuft_zaehler"));
                for (int t = 0; t < s->dn; t++) {
                    if (s->d[t].ordner || !unter_pfad(s->d[t].pfad, zo)) continue;
                    antwort rh = bef(a, BEF_ARCHIV_HOLEN, zs3(AR, quelle_pfad(AR, z[zi].ordner, s, &s->d[t]), VERB(AR, z[zi].ordner, "/staende/laeuft_zaehler", s->d[t].pfad), s->d[t].sha256));
                    if (rh.code != 200) { logz(a, VERB(AR, TP("   Trophäen-Gesamtzähler nicht aus der Sicherung lesbar: ", "   trophy totals not readable from the backup: "), rh.text ? rh.text : "")); zo_fehl = true; break; }
                }
            }
            r = zo_fehl ? (antwort){ 550, "550 Gesamtzähler nicht lesbar", 0 } : bef(a, BEF_PS4TR_ZAEHLER, zs3(AR, zk.e[q], zq, sl_join(AR, &beh, ",")));
            if (ist_archiv(s)) bef(a, BEF_SICHERUNG_WEG, VERB(AR, z[zi].ordner, "/staende/laeuft_zaehler"));
            if (zo_rechte) {
                antwort rr = bef(a, BEF_ZURUECK_RECHTE, zs2(AR, zo, zo_rechte));
                if (rr.code != 200) { zo_fehl = true; logz(a, VERB(AR, TP("   Rechte nicht gesetzt: ", "   permissions not set: "), zo, " (", rr.text ? rr.text : "", ")")); }
            }
        }
        if (r.code == 200) {
            int rr = 0, fl = 0; if (r.text) sscanf(r.text, "200 %d %d", &rr, &fl);
            logz(a, VERB(AR, TP("   zurückgeholt: Trophäen-Gesamtzähler – mit den zurückgeholten PS4-Spielen (", "   restored: trophy totals – with the restored PS4 games ("), r.text, ")"));
            sf_zeile_fertig(sfi[zi], !(fl > 0 || zo_fehl));   /* P3-4 */
            if (fl > 0) { fehler_n++; logz(a, a_fmt(AR, TP("   ACHTUNG: %d zurückgeholte PS4-Spiele stehen NICHT im Gesamtzähler dieser Sicherung – ihr Fortschritt ist da, zählt aber nicht mit (eine andere/neuere Sicherung des Gesamtzählers wählen)", "   WARNING: %d restored PS4 games are NOT in this backup's trophy totals – their progress is there but does not count (choose another/newer backup of the totals)"), fl)); }
            else if (zo_fehl) fehler_n++;   /* Prüfung 708 P3-2: Teilerfolg nie als Erfolg */
            else ok_n++;
            fertig[zi] = true;   /* Prüfung 718 P3-1 */
            continue;
        }
        fehler_n++; sf_zeile_fertig(sfi[zi], false);   /* P3-4 */
        logz(a, VERB(AR, TP("   Trophäen-Gesamtzähler nicht zurückgeholt (", "   trophy totals not restored ("),
                     KN->abbruch ? TP("angehalten", "stopped") : beh.n ? (r.text ? r.text : "") : TP("kein PS4-Spiel mit Fortschritt und Liste zurück", "no PS4 game with progress and list back"), ")"));
        /* Rückweg: nur Fortschritt dieses Kontos, der in diesem Lauf neu entstanden ist */
        int weg = 0, bleibt = 0;
        for (int i = 0; i < n; i++) {
            if (!neu_fs[i]) continue;
            const si_stand *s = &z[i].e->s[0];
            sliste ord = {0};
            for (int t = 0; t < s->dn; t++) {
                char k2[9], np[13];
                const char *pf = s->d[t].pfad, *sl = strrchr(pf, '/');
                const char *eltern = sl ? a_kopie_n(AR, pf, (size_t)(sl - pf)) : "";
                if (s->d[t].ordner) { if (zugriff_ps4tr_pfad(pf, k2, np) && !strcmp(k2, zk.e[q]) && !h_hat(&ord, pf)) sl_add(AR, &ord, pf); continue; }
                if (!zugriff_ps4tr_pfad(eltern, k2, np) || strcmp(k2, zk.e[q])) continue;
                antwort w = bef(a, BEF_DELE, pf);
                if (w.code >= 300 && stat_holen(a, pf, &d) != 0) bleibt++;
            }
            for (int t = 0; t < ord.n; t++) { antwort w = bef(a, BEF_RMD, ord.e[t]); if (w.code >= 300 && stat_holen(a, ord.e[t], &d) != 0) bleibt++; else weg++; }
        }
        /* P3-3/P3-4: nur den leeren Gesamtzähler-Ordner wegräumen, den GENAU DIESER Lauf angelegt hat (beh.n && nicht abgebrochen -> BEF_ZURUECK_ORDNER lief oben). RMD entfernt nur einen leeren Ordner; Erfolg ist 250. */
        /* Prüfung 727 P2-1: war er leer (von der PS5 angelegt), liegt er nach dem Rückweg wieder darin - der Ordner bleibt */
        if (beh.n && !KN->abbruch && !h_hat(&LEER_KONTEN, zk.e[q])) { antwort w = bef(a, BEF_RMD, zo); if (w.code >= 300 && stat_holen(a, zo, &d) != 0) bleibt++; else if (w.code < 300) weg++; }
        if (weg || bleibt) logz(a, bleibt ? TP("   eben zurückgeholter PS4-Fortschritt ließ sich nicht ganz wieder entfernen – bitte das Protokoll schicken", "   just restored PS4 progress could not be removed completely – please send the log")
                                          : TP("   eben zurückgeholter PS4-Fortschritt wieder entfernt – es ist alles wie vorher; bitte noch einmal zurückholen", "   just restored PS4 progress removed again – everything is as before; please restore again"));
        if (!bleibt) fertig[zi] = true;   /* Prüfung 718 P3-1: vollständig zurückgenommen - nichts Halbes */
        else if (!h_hat(&halbe, z[zi].e->schluessel)) sl_add(AR, &halbe, z[zi].e->schluessel);   /* Prüfung 727 P3-6: halb in DIESEM Lauf */
    }
    merk_nach(a, z, n, fertig, &halbe);   /* Prüfung 716 P2-1: der Gesamtzähler ist kein eigener halber Eintrag */
    a->abbrechbar = false;
    bool kachel_fehlt = KACHEL_SPAETER.n > 0 || TEIL_LISTE.n > 0;   /* Prüfung 712 P3-3: dann nicht grün; Prüfung 721 P2: auch Spielstände, die Sonys Liste nur teilweise führt */
    const char *kopf = KN->abbruch ? T("Zurückholen angehalten", "Restore stopped") : fehler_n || kachel_fehlt ? T("Zurückgeholt, mit Fehlern", "Restored, with errors") : T("Zurückgeholt", "Restored");
    const char *text = VERB(AR, KN->simulation ? T("SIMULATION – ", "SIMULATION – ") : "",
        a_fmt(AR, KN->simulation ? (ok_n == 1 ? T("1 Eintrag würde zurückgeholt", "1 entry would be restored") : T("%d Einträge würden zurückgeholt", "%d entries would be restored"))
                                 : (ok_n == 1 ? T("1 Eintrag zurückgeholt", "1 entry restored") : T("%d Einträge zurückgeholt", "%d entries restored")), ok_n),
        da_n ? a_fmt(AR, T(", %d waren schon da (bleiben, wie sie sind)", ", %d were already there (stay as they are)"), da_n) : "",
        fehler_n ? a_fmt(AR, T(", %d nicht (siehe Protokoll)", ", %d not (see log)"), fehler_n) : "", ".",
        nicht_text(a, &nicht, T("Nicht zurückgeholt: ", "Not restored: ")),
        KACHEL_SPAETER.n ? VERB(AR, T("\nDiese Kacheln hat Sony nicht eingetragen (siehe Protokoll): ", "\nSony did not add these tiles (see log): "),
                                sl_join(AR, &KACHEL_SPAETER, ", ")) : "",
        TEIL_LISTE.n ? VERB(AR, "\n", sl_join(AR, &TEIL_LISTE, ", "), ": ", T("Spielstände zurück, Sonys Liste führt nicht alle – siehe Protokoll", "saves restored, Sony's list does not show all – see log")) : "",   /* Prüfung 720/721 P2: nach der Schleife */
        ok_n && (KN->abbruch || KN->simulation) ? T("\nBitte die PS5 einmal neu starten, damit alles wieder angezeigt wird.", "\nPlease restart the PS5 once so that everything shows up again.") : "");
    if (fehler_n && !KN->simulation) {   /* NEU 1.9 (Handtest 21.12.2026: Laufwerk mitten im Zurückholen abgezogen - es stand nur "siehe Protokoll") */
        const char *ord = NULL;
        for (int i = 0; i < n && !ord; i++) if (z[i].wahl && z[i].ordner) ord = z[i].ordner;
        if (ord) {
            arena *ta = arena_neu(); kdliste kl = {0};
            bool da = KN->S->z->liste(KN->S->z, ta, ord, &kl).code == 226;
            arena_frei(ta);
            if (!da) {
                kopf = T("Zurückholen nicht fertig", "Restore not finished");
                text = VERB(AR, kern_pfad_ort(ord) == ORT_M2 ? T("Die M.2-SSD ist nicht mehr erreichbar.", "The M.2 SSD can no longer be reached.")
                                                             : T("Das USB-Laufwerk ist nicht mehr da – wurde es abgezogen, oder war die PS5 im Ruhemodus?", "The USB drive is gone – was it unplugged, or was the PS5 in rest mode?"),
                            kern_pfad_ort(ord) == ORT_M2 ? T(" Bitte die PS5 neu starten und noch einmal zurückholen – was nicht fertig wurde, ist dann in der Liste markiert.", " Please restart the PS5 and restore again – whatever did not finish is then marked in the list.")   /* Prüfung 720 P3 */
                                                         : T(" Bitte wieder anstecken und noch einmal zurückholen – was nicht fertig wurde, ist dann in der Liste markiert.", " Please plug it back in and restore again – whatever did not finish is then marked in the list."),
                            "\n", text);
            }
        }
    }
    if (ueb) logz(a, a_fmt(AR, TP("   %d Dateien bewusst nicht zurückgeholt (Sony legt sie selbst an)", "   %d files deliberately not restored (Sony creates them itself)"), ueb));
    if (tro_da) logz(a, a_fmt(AR, TP("   %d Trophäen-Dateien waren schon da und bleiben, wie sie sind (nur Fehlendes kommt zurück)", "   %d trophy files were already there and stay as they are (only missing ones come back)"), tro_da));
    logz(a, VERB(AR, kopf, " – ", text));
    stand(a, kopf, 100);
    if (ok_n && !KN->abbruch && !KN->simulation) {   /* 1.9 (da_Chris86 20.12.2026 10:51): gleich neu starten oder später */
        merk_ende(a);
        if (frage_wahl_neutral(a, VERB(AR, text, T("\n\nJetzt neu starten?", "\n\nRestart now?")), kopf, T("Später", "Later"), T("Jetzt neu starten", "Restart now"))) {
            logz(a, TP("Neustart gewählt.", "Restart chosen."));
            a->neustart_wunsch = true;
        } else {
            logz(a, TP("Neustart später gewählt.", "Restart later chosen."));
            melden(a, kopf, !fehler_n && !kachel_fehlt, VERB(AR, text, "\n\n", T("Bitte starte die PS5 bald neu. Bis dahin werden zurückgeholte Spiele, Kacheln und Spielstände eventuell nicht richtig angezeigt oder funktionieren noch nicht.",
                                                                 "Please restart the PS5 soon. Until then, restored games, tiles and saves may not show up correctly or may not work yet.")));
        }
        return;
    }
    melden(a, kopf, !fehler_n && !KN->abbruch, text);
}

/* NEU 1.9 (Schritt D): "Fehlendes zurückholen" - wie beim iPhone: Sicherung finden, nur fehlen/abweichen vorbelegt, einmal bestätigen */
/* Sicherung finden (USB/M.2, bei beiden fragen) und ihre Liste mit dem Abgleich holen. -1 = schon gemeldet (keine, nicht lesbar, abgebrochen) */
static int rueck_laden(ablauf *a, ablauf_rueck **z)
{
    stand(a, T("Sicherung wird gesucht …", "Looking for the backup …"), ABLAUF_UNBESTIMMT);
    ablauf_ziel zl[12]; int zn = ablauf_sicherung_ziele(a, zl, 12);
    const ablauf_ziel *usb = NULL, *m2 = NULL;
    for (int i = 0; i < zn; i++) if (zl[i].hat_sicherung) { if (zl[i].ort == ORT_M2) { if (!m2) m2 = &zl[i]; } else if (!usb) usb = &zl[i]; }
    if (!usb && !m2) {
        melden(a, T("Keine Sicherung gefunden", "No backup found"), false,
               T("Auf dem USB-Laufwerk und der M.2-SSD liegt keine Sicherung dieser PS5.\nSteckt das richtige USB-Laufwerk?", "There is no backup of this PS5 on the USB drive or the M.2 SSD.\nIs the right USB drive plugged in?"));
        return -1;
    }
    const ablauf_ziel *zi = usb && m2 ? (frage_wahl_neutral(a, T("Es gibt eine Sicherung auf dem USB-Laufwerk und eine auf der M.2-SSD. Von wo soll zurückgeholt werden?",
                                                         "There is a backup on the USB drive and one on the M.2 SSD. Where should it be restored from?"),
                                                    T("Zurückholen", "Restore"), T("USB-Laufwerk", "USB drive"), T("M.2-SSD", "M.2 SSD")) ? m2 : usb)
                                     : usb ? usb : m2;
    const char *grund = NULL;
    a->abbrechbar = true;
    int n = ablauf_rueck_liste(a, zi->wurzel, z, &grund);
    a->abbrechbar = false;
    if (KN->abbruch) { stand(a, T("Abgebrochen.", "Cancelled."), 0); return -1; }
    if (n < 0) { melden(a, T("Sicherung nicht lesbar", "Backup not readable"), false, grund ? grund : ""); return -1; }
    return n;
}
/* NEU 1.9 (Schritt D, Christian 15.12.2026: "gezielt wiederherstellen, nur was der Nutzer auswählt"): dieselbe Liste wie bei
 * "Fehlendes zurückholen", der Nutzer hakt selbst an. Vorbelegt ist, was fehlt oder abweicht; was auf der PS5 neuer ist, ist nicht
 * angehakt - hakt er es an, wird vor dem Überschreiben noch einmal gefragt (Entwurf: "bewusst anhakbar, dann mit Warnung"). */
static void selbst_zurueck_lauf(ablauf *a);
static void fehlendes_zurueck_lauf(ablauf *a);
static void rueck_auftrag(ablauf *a, void (*f)(ablauf *))
{
    ablauf_rueck_frei();   /* eine alte Liste (die Oberfläche zeigt sie nicht mehr - RW ist zu) */
    RUECK_AR = arena_neu(); arena *alt = SAR_LAUF; SAR_LAUF = RUECK_AR;
    f(a);
    SAR_LAUF = alt;   /* RUECK_AR bleibt, bis der Hauptfaden sie freigibt (die Zeilen können noch gezeichnet werden) */
}
void ablauf_selbst_zurueck(ablauf *a) { rueck_auftrag(a, selbst_zurueck_lauf); }
void ablauf_fehlendes_zurueck(ablauf *a) { rueck_auftrag(a, fehlendes_zurueck_lauf); }
/* NEU 1.9 (da_Chris86 20.12.2026: beim Zurückholen nur Buchstaben statt Kachelbildern): fehlt das Bild einer App auf der PS5, kommt ihr
 * icon0.png aus der Sicherung nach <Sicherung>/bilder/<Kennung>.png (einmal je Kennung, Prüfsumme wie beim Zurückholen) - die Oberfläche
 * zeigt es von dort (ablauf_bilder_ordner, nur lesen). Auf der PS5 wird dabei nichts verändert. */
const char *ablauf_bilder_ordner(void) { return BILDER_ORDNER; }
static void bilder_holen(ablauf *a, ablauf_rueck *z, int n)
{
    sliste fertig = {0}; int neu = 0;
    BILDER_ORDNER[0] = 0;   /* Prüfung 712 P3-9: je Zurückholen neu (anderes Ziel, Sicherung gelöscht) */
    for (int i = 0; i < n && !KN->abbruch; i++) {
        if (z[i].zustand != SI_FEHLT || !z[i].ordner || z[i].e->sn < 1) continue;
        if (!BILDER_ORDNER[0]) snprintf(BILDER_ORDNER, sizeof BILDER_ORDNER, "%s/bilder", z[i].ordner);
        char k[10]; kennung_aus(z[i].e->schluessel, k);
        if (!k[0] || h_hat(&fertig, k)) continue;
        si_datei d;
        if (stat_holen(a, VERB(AR, "/user/appmeta/", k, "/icon0.png"), &d) != 0) { sl_add(AR, &fertig, a_kopie(AR, k)); continue; }   /* die PS5 hat es (oder unklar) */
        const char *ziel = VERB(AR, z[i].ordner, "/bilder/", k, ".png");
        if (stat_holen(a, ziel, &d) != 0) { sl_add(AR, &fertig, a_kopie(AR, k)); continue; }
        const si_stand *s = &z[i].e->s[0];
        if (!ist_archiv(s)) continue;
        for (int t = 0; t < s->dn; t++) {
            const char *p = s->d[t].pfad; size_t l = strlen(p);
            if (s->d[t].ordner || l < 18 || strcmp(p + l - 18, "/sce_sys/icon0.png") || !strstr(p, k)) continue;
            antwort r = bef(a, BEF_ARCHIV_HOLEN, zs3(AR, quelle_pfad(AR, z[i].ordner, s, &s->d[t]), ziel, s->d[t].sha256));
            if (r.code == 200) { sl_add(AR, &fertig, a_kopie(AR, k)); neu++; }
            else logz(a, VERB(AR, TP("   Kachelbild aus der Sicherung nicht lesbar: ", "   tile image not readable from the backup: "), k, " (", r.text ? r.text : "-", ")"));
            break;
        }
    }
    if (neu) logz(a, a_fmt(AR, TP("Zurückholen: %d Kachelbilder aus der Sicherung (für Apps, die auf der PS5 fehlen)", "Restore: %d tile images from the backup (for apps missing on the PS5)"), neu));
}
static void selbst_zurueck_lauf(ablauf *a)
{
    ablauf_hintergrund_anhalten(a);
    ablauf_rueck *z = NULL;
    int n = rueck_laden(a, &z);
    if (n < 0) return;
    if (n == 0) { melden(a, T("Sicherung ist leer", "Backup is empty"), true, T("In der Sicherung liegt noch nichts.", "There is nothing in the backup yet.")); return; }
    if (!a->ui.rueck_wahl) { logz(a, TP("Selbst auswählen: diese Oberfläche kann keine Liste zeigen - nichts zurückgeholt", "Choose yourself: this interface cannot show a list - nothing restored")); return; }
    if (!KN->simulation) bilder_holen(a, z, n);   /* NEU 1.9 (20.12.2026): vor der Liste - sie zeigt die Bilder */
    for (int i = 0; i < n; i++) z[i].wahl = false;   /* Prüfung 728 (P3): nichts vorangehakt (da_Chris86 22.12.2026) - auch nicht für die Vorschau */
    zurueck_vorbereiten(a, z, n, NULL);   /* Prüfung 700 P3-6: vor der Liste */
    stand(a, T("Bitte auswählen, was zurückkommt", "Please choose what to restore"), ABLAUF_UNBESTIMMT);
    if (!a->ui.rueck_wahl(a->ui.ctx, z, n)) { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    int gew = 0, neuer = 0, unklar = 0;
    for (int i = 0; i < n; i++) if (z[i].wahl) {
        gew++;
        if (z[i].zustand == -1) { unklar++; continue; }   /* Prüfung 732 B1 */
        if (z[i].zustand != SI_NEUER) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel); char k[9]; bool tro = false;
        for (int j = 0; j < p.n && !tro; j++) tro = trophae_pfad(p.e[j], k);
        if (!tro) neuer++;   /* Prüfung 700 P2-3: Trophäen werden nie überschrieben - keine Warnung dafür */
    }
    if (gew == 0) { melden(a, T("Nichts gewählt", "Nothing selected"), true, T("Es wurde nichts zurückgeholt.", "Nothing was restored.")); return; }
    if (neuer && !frage_wahl(a, a_fmt(AR, neuer == 1 ? T("1 angehakter Eintrag ist auf der PS5 neuer als in der Sicherung.\nEr wird mit dem älteren Stand aus der Sicherung überschrieben.",
                                                          "1 ticked entry is newer on the PS5 than in the backup.\nIt will be overwritten with the older state from the backup.")
                                                       : T("%d angehakte Einträge sind auf der PS5 neuer als in der Sicherung.\nSie werden mit dem älteren Stand aus der Sicherung überschrieben.",
                                                          "%d ticked entries are newer on the PS5 than in the backup.\nThey will be overwritten with the older state from the backup."), neuer),
                              T("Neueres überschreiben?", "Overwrite newer?"), T("Abbrechen", "Cancel"), T("Überschreiben", "Overwrite")))
    { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    if (unklar && !frage_wahl(a, a_fmt(AR, T("Angehakt, aber auf der PS5 nicht ganz lesbar: %d (siehe Protokoll).\nZurückholen kann dort Vorhandenes überschreiben.",
                                              "Ticked but not fully readable on the PS5: %d (see the log).\nRestoring may overwrite what is there."), unklar),
                              T("Trotzdem zurückholen?", "Restore anyway?"), T("Abbrechen", "Cancel"), T("Zurückholen", "Restore")))
    { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }   /* Prüfung 732 B1 */
    logz(a, a_fmt(AR, TP("Selbst auswählen: %d von %d Einträgen angehakt (%d davon auf der PS5 neuer, %d nicht ganz lesbar)", "Choose yourself: %d of %d entries ticked (%d of them newer on the PS5, %d not fully readable)"), gew, n, neuer, unklar));
    ablauf_wiederherstellen(a, z, n);
}
static void fehlendes_zurueck_lauf(ablauf *a)
{
    ablauf_hintergrund_anhalten(a);
    ablauf_rueck *z = NULL;
    int n = rueck_laden(a, &z);
    if (n < 0) return;
    zurueck_vorbereiten(a, z, n, NULL);   /* Prüfung 699 P2-5: nur ankündigen, was wirklich zurückkommt */
    sliste l = {0}; int gew = 0, neuer = 0;
    for (int i = 0; i < n; i++) {
        if (z[i].zustand == SI_NEUER) neuer++;
        if (!z[i].wahl) continue;
        gew++;
        if (l.n < 15) sl_add(AR, &l, VERB(AR, "   ", z[i].e->text ? z[i].e->text : z[i].e->schluessel));
    }
    if (gew == 0) {
        melden(a, T("Alles ist da", "Everything is there"), true,
               VERB(AR, T("Auf der PS5 fehlt nichts aus der Sicherung.", "Nothing from the backup is missing on the PS5."),
                    neuer ? a_fmt(AR, T("\n%d Einträge sind auf der PS5 neuer als in der Sicherung – sie bleiben, wie sie sind.", "\n%d entries are newer on the PS5 than in the backup – they stay as they are."), neuer) : ""));
        return;
    }
    const char *liste = sl_join(AR, &l, "\n");
    if (gew > 15) liste = VERB(AR, liste, a_fmt(AR, T("\n   … und %d weitere", "\n   … and %d more"), gew - 15));
    if (!frage_wahl_neutral(a, VERB(AR, gew == 1 ? T("Das fehlt auf der PS5 und kommt zurück:\n", "This is missing on the PS5 and will be restored:\n")
                                       : a_fmt(AR, T("Diese %d Einträge fehlen auf der PS5 und kommen zurück:\n", "These %d entries are missing on the PS5 and will be restored:\n"), gew),
                            liste, T("\n\nWas auf der PS5 neuer ist, bleibt, wie es ist.", "\n\nAnything newer on the PS5 stays as it is.")),
                    T("Fehlendes zurückholen", "Restore what is missing"), T("Abbrechen", "Cancel"), T("Zurückholen", "Restore")))
    { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    ablauf_wiederherstellen(a, z, n);
}
