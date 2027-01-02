/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.0 - Reiter und Titel-Kacheln (NEU 2.0, Arbeitsplan N3, Entscheidungen da_Chris86 26.12.2026)
 *
 * Nur Anzeige: fasst die Blöcke der sieben Bereiche (kern_bloecke) zu Kacheln je Titel zusammen und verteilt sie auf drei Reiter
 * wie auf dem PS5-Startbildschirm:
 *   Spiele   = Bereich 1 (Spiele) der Erkennung - unverändert so, wie Sony den Titel einträgt
 *   Medien   = Bereich 6 (Apps); Programme ohne Kachel auf der PS5 stehen dort einzeln in einem eigenen Abschnitt (27.12.2026 15:40)
 *   Weiteres = Spielstände (2), Trophäen (3), Sonstiges (5), Jailbreak (7) und Bilder & Videos, die keinem Titel gehören
 * Bilder & Videos (4) kommen in die Kachel ihres Titels. Was gelöscht wird, ändert sich nicht: jede Zeile behält Haken, Sperre, Art
 * und Ampel wie bisher.
 * Abgleich 1.9 (27.12.2026, E1-E4): einen Titel hat ein Eintrag unter Bilder & Videos nur über seine Aufnahmen (AufnSpiel) oder eine
 * Titel-Kennung in seinem Text ("Unfertige Aufnahme von X (PPSA...)") - nie über den Pfad (NPXS40087 ist der Ordner der Mediengalerie,
 * nicht der eines Spiels). Systemmenü (NPXS), "Vorschaubilder ohne Aufnahme" und "Leere Aufnahme-Zwischenordner" (Sammeleinträge über
 * mehrere Spiele) stehen darum unter Weiteres -> Bilder & Videos. Aufnahmen aus PS5 Cleanup (PSCL00002) gehören zur Kachel PS5 Cleanup
 * (PSCL00001); gibt es die nicht, stehen sie unter Weiteres - nie eine zweite Kachel "PS5 Cleanup".
 * ENTSCHEIDUNG da_Chris86 26.12.2026 22:43: Spielstände und Trophäen komplett unter Weiteres - je eine Kachel "Spielstände" und
 * "Trophäen" (Bereichsname, Bereichssymbol), geöffnet die Liste über alle Spiele; in den Spiel-Kacheln stehen sie nicht mehr (vorher kamen
 * sie über kern_block_kennung in die Kachel ihres Titels). Nur Anzeige - Löschregeln (PS4-Paket, Sperren) unverändert.
 *
 * Zuordnung je Block über eine Kennung (block_kennung). Kennungen eines installierten Spiels aus Sonys Angaben (VERKNUEPFT, VERK_SPST)
 * zählen als dasselbe Spiel, außer ihre Daten tragen einen anderen Namen (F-045). Zu einem installierten Titel kommt ein Rest NUR über Kennung/Sonys Angaben (Regel 02.11.2026).
 * Reste ohne installierten Titel werden zusätzlich bei exakt gleichem Namen zusammengeführt (REITER_NAME_ZUSAMMEN, Regionen).
 * NEU 2.0 (Konsolentest .43 26.12.2026: GTA VI, RDR2, DRIVECLUB, L.A. Noire standen mit nur PKG-Dateien auf dem USB-Laufwerk unter
 * "INSTALLIERT", die Info-Karte sagte "installiert"): ein Block "nur Installationsdateien" (Kopf PkgOhneSpiel) macht seinen Titel NICHT
 * installiert, sondern nur_pkg - eigener Abschnitt; Name ohne " · nicht installiert" (PkgOhneTitel). Auch nicht installierte Apps (PKG) stehen
 * so unter Medien statt unter Weiteres. Zuordnung über die Spielnummer der PKG-Datei (PkgId) - Haken und Löschen bleiben unverändert. */
#include "kern.h"
#include <string.h>

#define REITER_NAME_ZUSAMMEN 1

static bool rz_alnum(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

/* erste frei stehende Kennung AAAA00000 in s (Großbuchstaben + 5 Ziffern) */
static bool rz_kennung_in(const char *s, char out[10])
{
    if (!s) return false;
    for (const char *p = s; *p; p++) {
        if (p > s && rz_alnum(p[-1])) continue;
        int i = 0; while (i < 4 && p[i] >= 'A' && p[i] <= 'Z') i++;
        if (i != 4) continue;
        int d = 0; while (d < 5 && p[4 + d] >= '0' && p[4 + d] <= '9') d++;
        if (d == 5 && !rz_alnum(p[9])) { memcpy(out, p, 9); out[9] = 0; return true; }
    }
    return false;
}

/* Trophäen-Kennung NPWR00000_00 im Pfad */
static bool rz_npwr_in(const char *s, char out[13])
{
    const char *p = s ? strstr(s, "NPWR") : NULL;
    while (p) {
        int d = 0; while (d < 5 && p[4 + d] >= '0' && p[4 + d] <= '9') d++;
        if (d == 5 && p[9] == '_' && p[10] >= '0' && p[10] <= '9' && p[11] >= '0' && p[11] <= '9') { memcpy(out, p, 12); out[12] = 0; return true; }
        p = strstr(p + 4, "NPWR");
    }
    return false;
}

/* Spielstand-Kennung aus /user/home/<Konto>/savedata(_prospero)/<Kennung>/... */
static bool rz_spst_in(const char *p, char out[10])
{
    if (!p || strncmp(p, "/user/home/", 11)) return false;
    const char *s = strstr(p, "/savedata");
    if (!s) return false;
    const char *e = strchr(s + 1, '/');
    return e && rz_kennung_in(e + 1, out) && !strncmp(e + 1, out, 9);
}

/* dieselbe Kennung wie ein installiertes Spiel laut Sonys Angaben. F-045 (da_Chris86 29.12.2026 18:19, .44: 40 Bilder aus GTA V standen in der
 * Kachel von GTA VI): die Angabe erlaubt nur gemeinsame Zusatzinhalte (serviceIdForSharing), es muss nicht dasselbe Spiel sein. Tragen die Daten der
 * Kennung einen anderen Namen (name_belegt, B13), ist sie ein eigenes Spiel */
static const char *rz_kanon(kern *k, arena *a, const char *id)
{
    if (mt_hat(&k->VERK_ANDERS, id)) return a_kopie(a, id);
    const char *v = mt_hole(&k->VERKNUEPFT, id);
    if (v && v[0]) return v;
    v = mt_hole(&k->VERK_SPST, id);
    if (v && v[0]) return v;
    return a_kopie(a, id);
}

/* Abgleich 1.9 (E4): Aufnahmen aus PS5 Cleanup liegen unter seinem Startordner PSCL00002 - der Titel ist PS5 Cleanup (PSCL00001) */
static const char *rz_eigen(const char *id) { return id && !strcmp(id, "PSCL00002") ? "PSCL00001" : id; }

/* Abgleich 1.9 (E1-E3): Titel-Kennung im Text eines Eintrags unter Bilder & Videos - die erste frei stehende Kennung, die kein
 * Systemprogramm (NPXS) ist; keine = der Eintrag gehört zu keinem Titel */
static bool rz_aufn_kennung(const char *s, char out[10])
{
    for (const char *p = s; p && *p; ) {
        if (!rz_kennung_in(p, out)) return false;
        if (strncmp(out, "NPXS", 4)) return true;
        p = strstr(p, out) + 9;
    }
    return false;
}

/* Kennung des Titels, zu dem ein Block gehört; NULL = gehört zu keinem Titel */
static const char *block_kennung_bauen(kern *k, arena *a, const kblock *b)
{
    const eintrag *f = b->kopf;
    char id[13];
    if (!f) return NULL;
    if (f->AufnSpiel && f->AufnSpiel[0]) {
        if (!strncmp(f->AufnSpiel, "NPXS", 4)) return NULL;                 /* Systemmenü: kein Titel */
        return rz_kanon(k, a, rz_eigen(f->AufnSpiel));
    }
    if (f->Kat == 4) return rz_aufn_kennung(f->TextBasis, id) ? rz_kanon(k, a, rz_eigen(id)) : NULL;   /* Abgleich 1.9 (E1-E3): nie über den Pfad */
    if (f->KachelId && f->KachelId[0]) return rz_kanon(k, a, f->KachelId);
    if (f->PkgOhneSpiel && f->PkgId && f->PkgId[0]) return rz_kanon(k, a, f->PkgId);   /* NEU 2.0: Spielnummer aus Kopf bzw. Dateiname der PKG */
    for (int j = 0; j < b->teile.n; j++) {
        const eintrag *g = b->teile.e[j];
        const char *p = g->PfadeBasis.n ? g->PfadeBasis.e[0] : NULL;
        if (g->Art == ART_TR_ZAEHLER) return NULL;                            /* Gesamtzähler eines Kontos: kein Titel */
        if (rz_spst_in(p, id)) return rz_kanon(k, a, id);
        if (rz_npwr_in(p, id)) {
            const char *t = mt_hole(&k->NPWR_KACHEL, id);
            return t ? rz_kanon(k, a, t) : a_kopie(a, id);
        }
    }
    if (rz_kennung_in(f->TextBasis, id) || (f->PfadeBasis.n && rz_kennung_in(f->PfadeBasis.e[0], id))) return rz_kanon(k, a, id);
    return NULL;
}
const char *kern_block_kennung(kern *k, arena *a, const kblock *b) { const abfall m = abfall_an(); return abfall_aus(m, a, block_kennung_bauen(k, m.a, b)); }   /* F-111 */

/* E-2912-07 (da_Chris86 29.12.2026 19:19 bis 19:27, .44: 77 Zeilen auf neun Seiten unter "Sonstiges", davon 52 Protokolle von PS5 Cleanup und neun
 * leere Spielordner - "ist das richtig zugeordnet?", "wieso kommen die Cleanup-Logs nicht einfach in die Kachel?"): Reste eines Spiels stehen in
 * der Kachel ihres Spiels, wenn es eine gibt, die Protokolle in der von PS5 Cleanup. Nie eine neue Kachel - sonst weiter unter Sonstiges */
const char *kern_leerer_spielordner(arena *a, const eintrag *f, char id[10])
{
    if (!f || f->Kat != 5 || !f->NurLeer || !f->PfadeBasis.n) return NULL;
    const char *p = f->PfadeBasis.e[0]; if (!strncmp(p, M2 "/", sizeof M2) || !strncmp(p, USB_ERW "/", sizeof USB_ERW)) p = strchr(p + 5, '/');   /* 2.1 (F-120): auch auf der M.2 und dem USB-Speicher */
    if (strncmp(p, "/user/app/", 10) || strlen(p) != 19 || !rz_kennung_in(p + 10, id)) return NULL;
    const char *t = f->TextBasis, *vs[] = { T("Reste: leerer Spielordner von ", "Leftovers: empty game folder of "), "Reste: leerer Spielordner von ", "Leftovers: empty game folder of " };
    for (int i = 0; t && i < 3; i++) {
        size_t l = strlen(vs[i]); t = strstr(f->TextBasis, vs[i]); if (!t) { t = f->TextBasis; continue; }   /* davor kann der Ort stehen ("M.2 – ") */
        const char *e = strstr(t + l, a_fmt(a, " (%s)", id)); return e ? a_kopie_n(a, t + l, (size_t)(e - t - l) + 12) : a_kopie(a, id);
    }
    return a_kopie(a, id);
}
bool kern_cleanup_protokoll(const eintrag *f) { return f && f->Art == ART_PROTOKOLL; }   /* kern_art.c protokoll_datei: nur die Dateien mit ihrem eigenen Namen, nie ein Ordner (Prüfung 778 P3-5) */
/* E-3012-04 (da_Chris86 30.12.2026 17:27, .24: "auch hier haben wir wieder das Problem mit der Zuordnung. Unter Sonstiges" - Gran Turismo 7 stand zweimal da, einmal
 * als Web-Zwischenspeicher, einmal als Installationsdaten): Kennung eines Rests, der genau einem Titel gehört (alle seine Pfade; nie etwas Rotes oder Gesperrtes,
 * nie Sonys eigene Kennungen) - sonst NULL. Nur Anzeige: unter Sonstiges ist damit ein Spiel eine Zeile */
const char *kern_rest_spiel(kern *k, arena *a, const eintrag *f)
{
    char id[13] = "", x[13];
    if (!f || f->Kat != 5 || f->Gesperrt || f->Sich || !f->PfadeBasis.n || kern_ampel(f) == AMPEL_ROT || kern_cleanup_protokoll(f)) return NULL;
    for (int i = 0; i < f->PfadeBasis.n; i++) {
        if (!rz_kennung_in(f->PfadeBasis.e[i], x) || !strncmp(x, "NPXS", 4)) return NULL;
        if (!id[0]) memcpy(id, x, 10); else if (strcmp(id, x)) return NULL;
    }
    return rz_kanon(k, a, id);
}
static const char *rz_tab_name(kern *k, const char *id)
{
    const mtab *q[] = { &k->NAMEN_CACHE, &k->REST_NAMEN, &k->SPST_TITEL, &k->PROT_NAMEN, &k->PKG_NAMEN, &k->GALERIE_NAMEN };
    for (int i = 0; i < 6; i++) { const char *v = mt_hole(q[i], id); if (v && v[0]) return v; }
    return NULL;
}
const char *kern_rest_spiel_name(kern *k, arena *a, const char *id)   /* Name wie in den Zeilen, zuletzt aus der eingebauten Liste; NULL = unbekannt */
{
    const char *n = rz_tab_name(k, id); if (n) return n;
    n = kern_titel_liste(a, id); return n && n[0] ? n : NULL;
}
static const char *rz_rest_titel(kern *k, arena *a, const kblock *b, mtab *nach_id, const pliste *alle)
{
    char id[13] = "", x[13]; const eintrag *f = b->kopf;
    if (!f) return NULL;
    bool prot = true; for (int j = 0; j < b->teile.n; j++) if (!kern_cleanup_protokoll(b->teile.e[j])) prot = false;
    bool sich = b->teile.n > 0; for (int j = 0; j < b->teile.n && sich; j++) if (!((const eintrag *)b->teile.e[j])->Sich) sich = false;   /* E-2912-09: die Sicherung auch von der M.2 in die Kachel von PS5 Cleanup (Prüfung 780) */
    if (prot || sich) return mt_hole(nach_id, "PSCL00001") ? "PSCL00001" : NULL;
    for (int j = 0; j < b->teile.n; j++) {   /* nie, was danach endgültig weg ist, und nur, was genau einem Titel gehört (nicht "Share-Einstellungen (33)") */
        const eintrag *g = b->teile.e[j]; if (g->Gesperrt || kern_ampel(g) == AMPEL_ROT) return NULL;
        for (int i = 0; i < g->PfadeBasis.n; i++) {
            if (!rz_kennung_in(g->PfadeBasis.e[i], x) || !strncmp(x, "NPXS", 4)) return NULL;
            if (!id[0]) memcpy(id, x, 10); else if (strcmp(id, x)) return NULL;
        }
    }
    if (!id[0]) return NULL;
    const char *c = rz_kanon(k, a, id); ktitel *t = mt_hole(nach_id, c);
    if (t) return t->ohne_kachel ? NULL : c;
    /* andere Fassung desselben Spiels (leerer Ordner der PS4-Fassung, die PS5-Fassung ist da): zu einem installierten Titel sonst nur über Kennung
     * (Regel 02.11.2026) - ein leerer Ordner kann nichts mitnehmen, darum hier auch bei genau gleichem Namen */
    char lid[10]; const char *n = kern_leerer_spielordner(a, f, lid); if (!n) return NULL;
    const char *e = strstr(n, a_fmt(a, " (%s)", lid)); if (!e) return NULL; n = a_kopie_n(a, n, (size_t)(e - n));
    for (int i = 0; i < alle->n; i++) { const ktitel *u = alle->e[i]; if (u->reiter == REITER_SPIELE && !u->ohne_kachel && !(u->nur_pkg && !u->installiert) && u->name && kern_titel_gleich(u->name, n)) return u->id; }
    return NULL;
}

/* Name eines Titels, der nicht mehr da ist: aus Sonys verbliebenen Angaben (wie die Zeilen), sonst der Name des Blocks ohne
 * Vorsatz ("Aufnahmen von ") und ohne Zusatz in Klammern bzw. nach " – " */
static const char *rz_name(kern *k, arena *a, const char *id, const kblock *b)
{
    const char *tn = rz_tab_name(k, id); if (tn) return tn;
    const char *n = kern_name(a, b->kopf);
    if (!n) return id;
    const char *vs[] = { T("Aufnahmen von ", "Captures of "), "Aufnahmen von ", "Captures of " };
    for (int i = 0; i < 3; i++) { size_t l = strlen(vs[i]); if (!strncmp(n, vs[i], l)) { n += l; break; } }
    const char *weg[] = { T(", nicht mehr auf der Konsole", ", no longer on the console"), ", nicht mehr auf der Konsole", ", no longer on the console" };
    for (int i = 0; i < 3; i++) { const char *w = strstr(n, weg[i]); if (w) { n = a_fmt(a, "%.*s%s", (int)(w - n), n, w + strlen(weg[i])); break; } }
    const char *e = strstr(n, " ("), *e2 = strstr(n, " \xe2\x80\x93 ");
    if (e2 && (!e || e2 < e)) e = e2;
    return e ? a_fmt(a, "%.*s", (int)(e - n), n) : n;
}

/* NEU 2.0 (27.12.2026, da_Chris86 15:36: "Wieso wird es nicht unter Apps angezeigt ... da wo es hingehört? Wie bei der 1.9"): Programmdateien und
 * Tools ohne Kachel stehen wie in 1.9 bei den Apps - jedes mit eigener Kachel (Name, Bild, Größe) in einem eigenen Abschnitt unter Medien.
 * Bis dahin steckten alle zusammen in EINER Kachel unter Weiteres (Auslegung von Claude vom 26.12., keine Entscheidung). Was nur zu einer App
 * gehören könnte ("gehört zu ..."), bleibt eine eigene Kachel - nie still mit der App zusammen. */
static bool rz_mit_kachel(const kblock *b)
{
    const eintrag *f = b->kopf;
    return f && ((f->KachelId && f->KachelId[0]) || f->Kachel) && b->gruppe == 0 && !b->ohne_kachel;
}

int kern_reiter_von_kat(int kat) { return kat == 1 ? REITER_SPIELE : kat == 6 ? REITER_MEDIEN : REITER_WEITERES; }

/* NEU 2.0 (.43 26.12.2026): Block "nur Installationsdateien" - Spiel bzw. App nicht installiert, nur PKG-Dateien da */
static bool rz_nur_pkg(const kblock *b) { return b->kopf && b->kopf->PkgOhneSpiel; }

static ktitel *rz_neu(arena *a, pliste *alle, const char *id, const char *name, int reiter)
{
    ktitel *t = a_hole(a, sizeof *t);
    memset(t, 0, sizeof *t);
    t->id = id; t->name = name; t->reiter = reiter; t->groesse_da = true;
    pl_add(a, alle, t);
    return t;
}

/* Kennung der Kachel eines Programms ohne Kachel: aus allen Pfaden und dem Text seiner ersten Zeile - bleibt bei jedem Nachschauen gleich und
 * unterscheidet auch zwei Programme mit demselben ersten Pfad (Prüfung 758); nur bei völlig gleichen Zeilen eine Nummer dahinter */
static const char *rz_programm_id(arena *a, mtab *nach_id, const kblock *b)
{
    const eintrag *f = b->kopf; uint32_t h = 2166136261u;
    for (int i = -1; f && i < f->PfadeBasis.n; i++) for (const char *s = i < 0 ? f->Text ? f->Text : "" : f->PfadeBasis.e[i]; ; s++) { h ^= (unsigned char)*s; h *= 16777619u; if (!*s) break; }
    const char *id = a_fmt(a, "PRG%08x", h);
    for (int i = 2; mt_hole(nach_id, id); i++) id = a_fmt(a, "PRG%08x_%d", h, i);
    return id;
}
/* NEU 2.0 (E-2712-18, da_Chris86 27.12.2026 17:37/17:54: "die mit Payload Manager runtergeladen worden sind ... sollen ja auch im Payload Manager
 * landen", "am USB-Stick wirklich das drin, was keine App baut"): was ein Payload-Verwalter aufbewahrt, steht in SEINER Kachel (heruntergeladen
 * und selbst hochgeladen getrennt), die Programmdateien auf dem USB-Stick in EINER Kachel - außer das Programm hat schon eine eigene Kachel
 * (App oder eigene Einstellungen auf der Konsole), dann stehen sie dort. Jeder Eintrag steht in genau einer Kachel; liegt noch eine Kopie
 * woanders, sagt es die Zeile (kblock.auch). Ersetzt für diese Dateien E-2612-11 und E-2712-14. Nur Anzeige - Haken und Löschregeln je Eintrag
 * wie bisher. Hat der Verwalter keine Kachel (nichts mehr von ihm da), bleibt alles wie vorher. */
static const char *rz_ablage(arena *a, const eintrag *f, bool *hoch)   /* "/user/data/<Verwalter>", wenn ALLES von f in dessen payloads/repo bzw. payloads/local liegt */
{
    const char *v = NULL; size_t vl = 0;
    if (f->Kat != 6 || f->Kachel || f->Gesperrt || f->PkgArt) return NULL;
    for (int i = 0; i < f->PfadeBasis.n; i++) {
        const char *p = f->PfadeBasis.e[i], *s = strncmp(p, "/user/data/", 11) ? NULL : strchr(p + 11, '/');
        if (!s || s == p + 11) return NULL;
        bool h = !strncmp(s, "/payloads/local/", 16) && s[16], r = !strncmp(s, "/payloads/repo/", 15) && s[15];
        if (!h && !r) return NULL;
        if (!v) { v = p; vl = (size_t)(s - p); *hoch = h; }
        else if ((size_t)(s - p) != vl || strncmp(p, v, vl) || h != *hoch) return NULL;
    }
    return v ? a_kopie_n(a, v, vl) : NULL;
}
static bool rz_stickdatei(const eintrag *f)
{
    return f->Kat == 6 && f->Ort == ORT_USB_LAUFWERK && !f->Kachel && !f->Gesperrt && !f->PkgArt && f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], "(?i)\\.(elf|self|bin|plugin)$");
}
/* gehört zum Payload-Verwalter mit dem Ordner v ("/user/data/pldmgr") selbst: eine Zeile unter Apps, die ganz in seinem Ordner liegt und nicht nur aus
 * Programmen besteht. Lose Dateien direkt in payloads/repo bzw. payloads/local stehen mit in dieser Zeile (Prüfung 759 P3-1). Eine Regel für die
 * Kacheln und für die Rückfrage beim Löschen (ablauf.c verwalter_von, Prüfung 759 P3-3). */
bool kern_verwalter_eigen(const eintrag *f, const char *v)
{
    size_t l = strlen(v); bool eigen = false;
    if (f->Kat != 6 || f->Gesperrt || f->PkgArt) return false;
    for (int i = 0; i < f->PfadeBasis.n; i++) {
        const char *p = f->PfadeBasis.e[i]; if (strncmp(p, v, l) || (p[l] && p[l] != '/')) return false;
        if (strncmp(p + l, "/payloads/local/", 16) && strncmp(p + l, "/payloads/repo/", 15)) eigen = true;
    }
    return eigen;
}
typedef struct { const char *pfad, *name; int wirt; pliste teile[2], auch[2]; } rz_verw;   /* wirt: Stelle des Blocks, in dessen Kachel er steht; [0] heruntergeladen, [1] hochgeladen */
static void rz_zahlen(kern *k, arena *a, kblock *b)
{
    b->bytes = 0; b->groesse_da = true; b->gekappt = false;
    for (int i = 0; i < b->teile.n; i++) { groesse *g = kern_eintrag_groesse_in(k, a, b->teile.e[i], true); if (!g) b->groesse_da = false; else { b->bytes += g->Bytes; if (g->Gekappt) b->gekappt = true; } }
}
static kblock *rz_sammel(kern *k, arena *a, int art, const char *name, const pliste *p, const pliste *auch, int sortierung)
{
    kblock *b = a_hole(a, sizeof *b); memset(b, 0, sizeof *b);
    int n = p->n; int *o = a_hole(a, sizeof(int) * (size_t)(n + 1)); long long *by = a_hole(a, sizeof(long long) * (size_t)(n + 1)); const char **nm = a_hole(a, sizeof(char *) * (size_t)(n + 1)); bool alle = true;
    if (sortierung == SORT_AZ) for (int i = 0; i < n; i++) nm[i] = kern_name(a, p->e[i]);   /* Prüfung 759 P3-4: Namen nur einmal bilden */
    for (int i = 0; i < n; i++) { groesse *g = kern_eintrag_groesse_in(k, a, p->e[i], true); by[i] = g ? g->Bytes : 0; if (!g) alle = false; }
    for (int i = 0; i < n; i++) {   /* A-Z bzw. größte zuerst (sobald alles gezählt ist) - stabil */
        int j = i - 1;
        while (j >= 0 && (sortierung == SORT_AZ ? kern_vergleich_namen(nm[i], nm[o[j]]) < 0 : alle && by[i] > by[o[j]])) { o[j + 1] = o[j]; j--; }
        o[j + 1] = i;
    }
    b->auch = a_hole(a, sizeof(char *) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) { pl_add(a, &b->teile, p->e[o[i]]); b->auch[i] = auch->e[o[i]]; }
    b->kopf = b->teile.e[0]; b->name = name; b->sammel = art;
    rz_zahlen(k, a, b);
    return b;
}
/* F-068 (30.12.2026, Rundgang .24/.43): Name der Kachel eines Programms ohne eigene Kachel. Sein Block heißt wie seine erste Zeile ("cheatrunner –
 * Einstellungen und eigene Cheats und Patches", "Kachel ohne Dateien: Share Factory Studio (PPSA01280) – Sonys Kachel, ...") - auf der Kachel war das
 * abgeschnitten. Hier nur, wie das Programm heißt; was es ist, steht in der Zeile darin */
static const char *rz_programm_name(arena *a, const char *n)
{
    if (!n) return n;
    const char *oh = T("Kachel ohne Dateien: ", "Tile without files: "), *zu = T(" – gehört zu ", " – belongs to "), *p;
    if (!strncmp(n, oh, strlen(oh))) {
        const char *s = n + strlen(oh), *kl = NULL, *q = s;
        while ((q = strstr(q, " (")) != NULL) { kl = q; q += 2; }
        return kl && kl > s ? a_kopie_n(a, s, (size_t)(kl - s)) : s;
    }
    if ((p = strstr(n, zu)) != NULL && !strstr(p + strlen(zu), " / ") && strlen(p + strlen(zu)) > 1) return a_kopie(a, p + strlen(zu));
    p = strstr(n, " – "); if (!p) p = strstr(n, "  (");
    return p && p > n ? a_kopie_n(a, n, (size_t)(p - n)) : n;
}
static int rz_abschnitt(const ktitel *t) { return t->installiert ? 0 : t->ohne_kachel ? 1 : t->nur_pkg ? 2 : 3; }

static void rz_dazu(arena *a, ktitel *t, kblock *b)
{
    pl_add(a, &t->bloecke, b);
    t->bytes += b->bytes;
    if (!b->groesse_da) t->groesse_da = false;
    if (b->kopf && b->kopf->Kat >= 1 && b->kopf->Kat <= KAT_ANZ) t->anz[b->kopf->Kat] += b->teile.n;
}

static bool rz_vor(const ktitel *x, const ktitel *y, int sortierung)
{
    int ax = rz_abschnitt(x), ay = rz_abschnitt(y);
    if (ax != ay) return ax < ay;   /* installiert, Programme ohne Kachel, nur Installationsdateien, Reste */
    if (ax == 1 && x->stick != y->stick) return x->stick;   /* E-2712-18: die Kachel des USB-Sticks zuerst */
    if (ax == 1) { int gx = x->haupt ? x->haupt->gruppe : 0, gy = y->haupt ? y->haupt->gruppe : 0; if (gx != gy) return gx < gy; }   /* wie 1.9: erst die Programme, dann die einzelnen Programmdateien */
    if (sortierung == SORT_AZ) { int c = kern_vergleich_namen(x->name, y->name); if (c) return c < 0; }
    return x->groesse_da && y->groesse_da && x->bytes > y->bytes;
}

/* Kacheln eines Reiters. Spiele/Medien: je Titel eine Kachel (installierte zuerst, unter Medien dann die Programme ohne Kachel, dann nur
 * Installationsdateien, dann "nicht mehr auf der Konsole"). Weiteres: je Bereich eine Kachel (Spielstände, Trophäen, Bilder & Videos ohne Titel, Sonstiges, Jailbreak) - id "KAT<n>". */
int kern_reiter_titel(kern *k, arena *a, int reiter, int sortierung, ktitel **aus)
{
    pliste alle = {0};
    mtab nach_id = mt_neu(true);
    static const int reihe[] = { 1, 6, 2, 3, 4, 5, 7 };
    for (int r = 0; r < 7; r++) {
        int kat = reihe[r];
        kblock *bl = NULL;
        int nb = kern_bloecke(k, a, kat, sortierung, &bl);
        rz_verw *vw = NULL; int nv = 0; ktitel **bt = NULL; pliste st = {0}, st_auch = {0};
        if (kat == 6) {   /* E-2712-18: welche Payload-Verwalter gibt es, und in welchem Block stehen sie selbst? */
            int m = 0; for (int i = 0; i < nb; i++) m += bl[i].teile.n;
            vw = a_hole(a, sizeof(rz_verw) * (size_t)(m + 1)); bt = a_hole(a, sizeof(ktitel *) * (size_t)(nb + 1));
            for (int i = 0; i < nb; i++) { bt[i] = NULL; for (int j = 0; j < bl[i].teile.n; j++) {
                bool h = false; const char *v = rz_ablage(a, bl[i].teile.e[j], &h); if (!v) continue;
                int q = 0; while (q < nv && strcmp(vw[q].pfad, v)) q++;
                if (q == nv) { memset(&vw[nv], 0, sizeof vw[nv]); vw[nv].pfad = v; vw[nv++].wirt = -1; }
            } }
            for (int q = 0; q < nv; q++) for (int runde = 0; runde < 2 && vw[q].wirt < 0; runde++) for (int i = 0; i < nb && vw[q].wirt < 0; i++) {
                if (runde == 0 && !rz_mit_kachel(&bl[i])) continue;   /* seine App geht vor seinem Ordner */
                for (int j = 0; j < bl[i].teile.n; j++) if (kern_verwalter_eigen(bl[i].teile.e[j], vw[q].pfad)) { vw[q].wirt = i; vw[q].name = bl[i].name; break; }
            }
        }
        for (int i = 0; i < nb; i++) {
            kblock *b = &bl[i];
            if (kat == 6) {
                kblock *rest = NULL; int weg = 0; bool nur_stick = !rz_mit_kachel(b) && !rz_nur_pkg(b);
                int *zu = a_hole(a, sizeof(int) * (size_t)(b->teile.n + 1));   /* je Teil: 0 bleibt, sonst Verwalter + 1, negativ = selbst hochgeladen */
                for (int j = 0; j < b->teile.n; j++) {
                    eintrag *e = b->teile.e[j]; bool h = false; const char *v = rz_ablage(a, e, &h); zu[j] = 0;
                    for (int q = 0; v && q < nv; q++) if (!strcmp(vw[q].pfad, v) && vw[q].wirt >= 0) zu[j] = h ? -(q + 1) : q + 1;
                    if (zu[j]) weg++; else if (!rz_stickdatei(e)) nur_stick = false;
                }
                const char *wv = NULL; for (int j = 0; j < b->teile.n; j++) if (zu[j]) { wv = vw[(zu[j] < 0 ? -zu[j] : zu[j]) - 1].name; break; }
                int bleibt = b->teile.n - weg; if (!bleibt) nur_stick = false;
                const char *wo = nur_stick ? T("USB-Stick", "USB drive") : bleibt ? b->name : NULL;
                for (int j = 0; j < b->teile.n; j++) {
                    int q = (zu[j] < 0 ? -zu[j] : zu[j]) - 1, h = zu[j] < 0;
                    if (q >= 0) { pl_add(a, &vw[q].teile[h], b->teile.e[j]); pl_add(a, &vw[q].auch[h], (void *)(vw[q].wirt == i ? NULL : wo)); }
                    else if (nur_stick) { pl_add(a, &st, b->teile.e[j]); pl_add(a, &st_auch, (void *)wv); }
                }
                if (!bleibt || nur_stick) continue;
                if (weg) {   /* was von diesem Programm bleibt (App, Einstellungen, seine ELF vom Stick) */
                    rest = a_hole(a, sizeof *rest); *rest = *b; rest->teile = (pliste){0}; rest->ebene = a_hole(a, sizeof(int) * (size_t)(bleibt + 1));
                    bool kopf_da = false;
                    for (int j = 0; j < b->teile.n; j++) { if (zu[j]) continue; if (b->teile.e[j] == b->kopf) kopf_da = true; rest->ebene[rest->teile.n] = b->ebene ? b->ebene[j] : 1; pl_add(a, &rest->teile, b->teile.e[j]); }
                    rest->ebene[0] = 0;
                    if (!kopf_da) { rest->kopf = rest->teile.e[0]; rest->name = rest->kopf->BlockName ? rest->kopf->BlockName : kern_name(a, rest->kopf); }
                    rest->ohne_kachel = b->ohne_kachel && bleibt > 1;
                    rz_zahlen(k, a, rest); b = rest;
                }
            }
            /* Entscheidung 22:43: Spielstände (2) und Trophäen (3) nie in eine Titel-Kachel - je eine Kachel unter Weiteres */
            const char *id = (kat == 2 || kat == 3 || kat == 7) ? NULL : kat == 5 ? rz_rest_titel(k, a, b, &nach_id, &alle) : kern_block_kennung(k, a, b);
            if (kat == 4 && id && !strcmp(id, "PSCL00001") && !mt_hole(&nach_id, id)) id = NULL;   /* Abgleich 1.9 (E4): ohne Kachel PS5 Cleanup unter Weiteres */
            bool prog = kat == 6 && !rz_mit_kachel(b) && !rz_nur_pkg(b);        /* Programm ohne Kachel: eigene Kachel unter Medien (App nur als PKG: dort im Abschnitt Installationsdateien) */
            if (prog) id = rz_programm_id(a, &nach_id, b);
            else if (!id && kat == 1) id = a_fmt(a, "BLOCK%p", (void *)b->kopf);   /* Spiel ohne Kennung: eigene Kachel */
            ktitel *t = id ? mt_hole(&nach_id, id) : NULL;
            if (!t && id && (kat == 1 || kat == 6)) {
                t = rz_neu(a, &alle, id, prog || (b->name && !strncmp(b->name, T("Kachel ohne Dateien: ", "Tile without files: "), strlen(T("Kachel ohne Dateien: ", "Tile without files: ")))) ? rz_programm_name(a, b->name)
                              : rz_nur_pkg(b) && b->kopf->PkgOhneTitel ? b->kopf->PkgOhneTitel : b->name, kern_reiter_von_kat(kat));
                t->ohne_kachel = prog;
                mt_setze(a, &nach_id, id, t);
            }
            if (!t && id) {                                                      /* Rest ohne installierten Titel */
                const char *nm = rz_name(k, a, id, b);
#if REITER_NAME_ZUSAMMEN
                for (int j = 0; j < alle.n && !t; j++) {
                    ktitel *u = alle.e[j];
                    if (!u->installiert && !u->nur_pkg && !u->ohne_kachel && u->reiter != REITER_WEITERES && u->name && nm && kern_titel_gleich(u->name, nm)) t = u;   /* nur_pkg: wie bis 2.0 nie über den Namen */
                }
#endif
                if (!t) t = rz_neu(a, &alle, id, nm && nm[0] ? nm : id, REITER_SPIELE);
                mt_setze(a, &nach_id, id, t);
            }
            if (!t) {                                                            /* gehört zu keinem Titel: Weiteres, je Bereich */
                const char *kid = a_fmt(a, "KAT%d", kat);
                t = mt_hole(&nach_id, kid);
                if (!t) { t = rz_neu(a, &alle, kid, kern_kat_name(kat), REITER_WEITERES); t->kat = kat; mt_setze(a, &nach_id, kid, t); }
            }
            if (t->ohne_kachel && kat != 5) t->haupt = b;
            else if ((kat == 1 || kat == 6) && t->reiter != REITER_WEITERES) {
                bool np = rz_nur_pkg(b);
                if (np) t->nur_pkg = true; else t->installiert = true;
                if (!t->haupt) t->haupt = b;
                else if (!np && rz_nur_pkg(t->haupt)) { t->haupt = b; t->name = b->name; }   /* installiert geht vor den PKG-Dateien */
            }
            rz_dazu(a, t, b);
            if (bt) bt[i] = t;
        }
        for (int q = 0; q < nv; q++) for (int h = 0; h < 2; h++) {   /* E-2712-18 */
            ktitel *t = vw[q].wirt >= 0 ? bt[vw[q].wirt] : NULL; const pliste *p = &vw[q].teile[h];
            if (!t || !p->n) continue;
            t->verwalter = true;
            rz_dazu(a, t, rz_sammel(k, a, h ? SAMMEL_HOCH : SAMMEL_GELADEN, a_fmt(a, h ? T("Selbst hochgeladene Programme (%d)", "Programs you uploaded (%d)") : T("Heruntergeladene Programme (%d)", "Downloaded programs (%d)"), p->n), p, &vw[q].auch[h], sortierung));
        }
        if (st.n) {
            ktitel *t = rz_neu(a, &alle, "STICK", T("USB-Stick – Programme", "USB drive – programs"), REITER_MEDIEN);
            t->ohne_kachel = t->stick = true; mt_setze(a, &nach_id, t->id, t);
            t->haupt = rz_sammel(k, a, SAMMEL_STICK, t->name, &st, &st_auch, sortierung); rz_dazu(a, t, t->haupt);
        }
    }
    for (int i = 0; i < alle.n; i++) { ktitel *t = alle.e[i]; if (t->installiert) t->nur_pkg = false; }
    int n = 0;
    ktitel **e = a_hole(a, sizeof(ktitel *) * (size_t)(alle.n + 1));
    for (int i = 0; i < alle.n; i++) { ktitel *t = alle.e[i]; if (t->reiter == reiter) e[n++] = t; }
    if (reiter != REITER_WEITERES)
        for (int i = 1; i < n; i++) { ktitel *v = e[i]; int j = i - 1; while (j >= 0 && rz_vor(v, e[j], sortierung)) { e[j + 1] = e[j]; j--; } e[j + 1] = v; }
    ktitel *o = a_hole(a, sizeof(ktitel) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) o[i] = *e[i];
    *aus = o;
    return n;
}
