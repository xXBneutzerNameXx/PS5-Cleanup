/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_art.c - NEU 1.0.7 (Grundlage da_Chris86 31.10.2026 13:12, doku/alt/1.0.7/PLAN_1.0.7.md):
 *  - Art jedes Eintrags (Spiel, Spielstand, Rest ...) -> Ampel und ein kurzer Satz in der Zeile ("endgültig weg").
 *  - Rot = endgültig weg: nie über "ganzen Bereich wählen", nur einzeln (die vollständige Bereinigung bleibt wie sie ist).
 *  - Update/Zusatzinhalt eines noch installierten Spiels geht nur mit dem Spiel (wie Sonys eigenes Löschen).
 *  - Satz vor dem Löschen: "Danach endgültig weg: ...".
 * Texte laut abgestimmter Textliste (Docs "PS5 Cleanup 1.0.7 – Texte je Eintrag", Freigabe 31.10.2026 13:16) und
 * den Recherchen (doku/recherche_*_2026-10-31.md). Nur Anzeige und Auswahl-Regeln - Pfade und Schutz bleiben unberührt.
 */
#include "kern.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
/* F-067: Teil einer App (Bereich Medien; unter Jailbreak stehen nur Apps wie YouTube und Netflix) - dann heißt es "App" statt "Spiel" */
#define APP_TEIL(f) ((f)->Kat == 6 || (f)->Kat == 7)

#define FUER_ALLE(f) for (int _i = 0; _i < k->Funde.n; _i++) for (eintrag *f = k->Funde.e[_i]; f; f = NULL)

static const char *ohne_ort(const eintrag *f)
{
    const char *v = kern_ort_vorsatz(f->Ort), *t = f->TextBasis ? f->TextBasis : "";
    /* NEU 1.0.7: Teil unter seiner Kachel ("   – USB-Stick – pldmgr_v0.6.3.elf"); seit 02.11.2026 (ein Block pro Kachel) auch ohne Ort -
     * das Einrücken zeichnet die Oberfläche selbst */
    if (txt_beginnt(t, "   – ")) t += strlen("   – ");
    return (v[0] && txt_beginnt(t, v)) ? t + strlen(v) : t;
}
static bool beg(const char *t, const char *de, const char *en) { return txt_beginnt(t, T(de, en)); }
static bool hat(const char *t, const char *de, const char *en) { return txt_enthaelt(t, T(de, en)); }

/* Schlüssel eines Ordnernamens: klein, nur Buchstaben/Ziffern (wie tool_schluessel in kern_suche.c) */
static void schluessel(const char *s, char *o, size_t max)
{
    size_t j = 0;
    for (; *s && j + 1 < max; s++) { char c = *s; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o[j++] = c; }
    o[j] = 0;
}
/* Recherche 31.10.2026 (doku/recherche_tooldaten_2026-10-31.md): in diesen Daten-Ordnern liegt Unersetzliches */
static const char *wichtig_was(const char *ordner)
{
    char s[64]; schluessel(ordner, s, sizeof s);
    if (!strncmp(s, "ps5cleanupsicherung", 19)) return T("Sicherungen samt Spielständen", "backups including saved data");   /* NEU 2.1 (F-137): am PC umbenannt oder kopiert ("..._alt") */
    if (!strcmp(s, "garlic")) return T("Spielstand-Backups", "saved-data backups");
    if (!strcmp(s, "ps5upload")) return T("Sicherungen samt Spielständen", "backups including saved data");
    if (!strcmp(s, "playden")) return T("Spielstände der PC-Spiele", "saves of the PC games");
    if (!strcmp(s, "etahen")) return T("eigene Cheats, Plugins und Spiel-Dumps", "own cheats, plugins and game dumps");
    if (!strcmp(s, "cheatrunner")) return T("eigene Cheats und Patches", "own cheats and patches");
    if (!strcmp(s, "neoenabler")) return T("Sicherungen deiner Patch-Dateien", "backups of your patch files");
    /* "user" (/data/user/patches): seit 1.0.9 bei APP_DATEN - Patch Manager (ps-patch-system), PS5-Test 09.11.2026 */
    const char *w = NULL;   /* NEU 1.0.9 (#146): Daten-Ordner bekannter Apps, in denen nachweislich eigene Dateien liegen */
    if (kern_bekannte_app(ordner, NULL, &w) && w) return w;
    if (kern_hb_app(ordner, NULL, &w) && w) return w;   /* NEU 1.9: Daten-Ordner einer App in /data/homebrew (PS5MC/Kodi) */
    return NULL;
}
/* NEU 1.0.7 (PS5-Test 03.11.2026): "Was ist wichtig" für die Zeile - feste Angabe aus der Recherche, sonst das, was im Ordner gefunden wurde */
static const char *wichtig_von(const eintrag *f, const char *dn)
{
    const char *w = dn ? wichtig_was(dn) : NULL;
    return w ? w : f->WichtigWas;
}
/* "deine eigenen Cheats" statt "deine eigene Cheats", nie "deine deine Spiel-Patches" (da_Chris86 03.11.2026) */
static const char *mit_deine(arena *a, const char *w)
{
    if (txt_beginnt(w, "eigene ")) return VERB(a, "deine eigenen ", w + strlen("eigene "));
    if (txt_beginnt(w, "deine ") || txt_beginnt(w, "your ") || txt_beginnt(w, "vermutlich ") || txt_beginnt(w, "probably ")) return w;
    if (SP_SPRACHE >= SP_ES) return w;   /* 1.5: Spanisch/Portugiesisch - die Übersetzungen sind ganze Wendungen ("tus ROMs", "archivos de juego de tu propio dump"); ein
                                         * vorangestelltes "tu"/"seu" passte nicht zu Mehrzahl und Geschlecht */
    return VERB(a, T("deine ", "your "), w);
}
/* NEU 1.0.10 (Codex-Prüfung 156): "von keinem Programm genannt" nur, wenn es stimmt - die Programme wurden gelesen und keines nennt den
 * Ordner (auch nicht nebenbei oder ohne klaren Gewinner); sonst bleibt es bei "Inhalt unbekannt" */
static bool rest_ungenannt(const eintrag *f)
{
    if (!kern_rezept_aktiv() || f->PfadeBasis.n == 0) return false;
    arena *a = arena_neu();
    htreffer m = h_mt(a, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
    bool r = m.ok && !kern_rezept_genannt(m.gr[1]);
    arena_frei(a);
    return r;
}
/* NEU 2.1 (F-136, Test an der .24 am 2.1.2027): liegen in Playdens Importordner mehrere Spiele und eins davon ist importiert, steht dieses für sich
 * (herausloesen) - der Rest hieß dann "neu herunterladen" und ging mit "ganzen Bereich wählen" mit. Auch das sind selbst kopierte PC-Spiele: rot wie der
 * ganze Ordner (wichtig_was). Auf USB und M.2 war das schon so (wichtig_laufwerk). */
static bool playden_import_rest(const eintrag *f)
{
    if (f->PfadeBasis.n == 0 || f->PlSpiel || f->PlSpst) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!txt_beginnt(f->PfadeBasis.e[j], "/user/data/playden-import/")) return false;
    return true;
}
static const char *daten_ordner(arena *a, const eintrag *f)   /* "garlic" aus /user/data/garlic bzw. /user/data/homebrew/garlic */
{
    if (f->PfadeBasis.n == 0) return NULL;
    htreffer m = h_mt(a, f->ToolOrdner ? f->ToolOrdner : f->RestVon ? f->RestVon : f->PfadeBasis.e[0], "^/user/data/(homebrew/)?([^/]+)$");   /* RestVon: NEU 1.6 */   /* Ordner: NEU 1.0.7 folder-source */
    return m.ok ? m.gr[2] : playden_import_rest(f) ? "playden-import" : NULL;
}
static bool spiel_sicherung(const eintrag *f)   /* LZ4-Game-Compressor: verschobene Originale (Recherche Widersprüche, Punkt 2) */
{
    for (int j = 0; j < f->PfadeBasis.n; j++) if (h_m(f->PfadeBasis.e[j], "(?i)/game-backups(/|$)")) return true;
    return false;
}
static bool gepacktes_spiel(const eintrag *f)   /* LZ4-Game-Compressor: <TitelID>-app_AMPR = gepacktes Spiel */
{
    for (int j = 0; j < f->PfadeBasis.n; j++) if (h_m(f->PfadeBasis.e[j], "[A-Z]{4}\\d{5}-app_AMPR(/|$)")) return true;
    return false;
}

static int art_von_kat(kern *k, const eintrag *f, int kat);
static bool playden_spielstand(const char *t) { return hat(t, " – Spielstände und Einstellungen (Playden)", " – saves and settings (Playden)"); }
/* NEU 1.0.10 (da_Chris86 12.11.2026 07:49): der Starter eines Spiels aus Playden (/data/homebrew/FAKE78xxx - Playden legt ihn bei der Installation
 * an, lapy.elf und eboot.bin) ist nicht rot: nichts Eigenes darin, und bliebe er beim Haken auf den Block Playden stehen, holte ShadowMount die
 * Kachel zurück - ohne Spieldateien. Gelb wie die Spieldateien ("über Playden neu installieren"). */
static bool playden_starter(const eintrag *f)   /* Codex-Prüfung 161 (1): nur mit Beleg aus dem Ordner (kern_suche.c), nie nach dem Namen */
{
    return f->SmDatei && f->PlaydenStarter;
}
/* NEU 1.0.10 (da_Chris86 14.11.2026 19:51, PS5-Test 19:38): Playdens eigener Daten-Ordner (Anmeldung, Spieleliste, Einstellungen) stand als
 * "neu herunterladen" da - geloescht startet Playden aber nicht mehr, bis man es neu einrichtet. Darum rot mit deutlichem Hinweis. Nur der
 * ganze Ordner /user/data/playden (nicht die einzelnen Spielstaende darunter, die haben eigene Zeilen). */
static bool playden_daten(const eintrag *f)
{
    if (f->PfadeBasis.n == 0 || f->PlSpst || f->SmDatei || playden_spielstand(f->TextBasis ? f->TextBasis : "")) return false;
    /* Codex-Pruefung 290 (P2): auch der Rest des Ordners, wenn Spielstaende als eigene Zeilen herausgeloest wurden (kits, logs, runtime-state ...) */
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        const char *q = f->PfadeBasis.e[j];
        if (strcmp(q, "/user/data/playden") != 0 && strncmp(q, "/user/data/playden/", 19) != 0) return false;
    }
    return true;
}
/* NEU 1.0.7 (02.11.2026): ein Eintrag, der unter seine Kachel gezogen wurde, bleibt, was er ist (Art aus seinem alten Bereich) - nur was
 * dort "Inhalt unbekannt" war, ist jetzt bekannt: Daten der App, wie bei Tool-Daten */
/* NEU 1.0.10 (da_Chris86 13.11.2026 00:34-00:35, "das sollte für alle gelten"): was jemand selbst in die Ablage eines Payload-Verwalters
 * hochgeladen hat (/user/data/<Verwalter>/payloads/local/<Name>, kern_suche.c ablage_ausgliedern) - der Verwalter kann es nicht neu
 * herunterladen. Schild "neu hochladen"; der Haken auf den Block nimmt es nicht mit (app.c nur_einzeln_teil), einzeln geht. */
/* NEU 1.0.10 (da_Chris86 14.11.2026 10:40), Antwort b): eine Sicherungskopie von Sonys App-Datenbank (app.db.<Programm>.bak) wird nie automatisch gewählt -
 * weder mit dem Haken auf den Block ihres Programms noch bei "ganzen Bereich wählen" oder der vollständigen Bereinigung. Einzeln geht. */
/* NEU 1.1 (da_Chris86 15.11.2026 07:11, wie in 1.0.10 beschrieben): beim Löschen laufen der Jailbreak, nanoDNS, der Payload Manager und die
 * FTP-Server weiter - außer genau sie sind zum Löschen gewählt: ihr Programm (Datei, deren Name mit dem Programmnamen beginnt) oder ihr
 * ganzer Datenordner (/user/data/<Name>, auch unter homebrew/ - nicht etwas darin). Dann werden sie vorher beendet ("ausgewählt heißt beendet und gelöscht"). Für alle
 * gleich, ohne Sonderregel je Programm; erkannt am Dateikopf, nie an einer Verknüpfung (Codex-Prüfung 315). (Bis 1.0.10 nur Payload Manager und zftpd - ftpsrv blieb laufen, obwohl so beschrieben.) */
/* NEU 1.3 (Rückmeldung #50, da_Chris86 19.11.2026: "wenn das die Fehler minimiert, dann machen wir das"): onionHEN wie etaHEN (beide werden
 * über den Lader nachgeladen und bringen Lader und kstuff mit) - Programmdatei OnionHEN.elf, Datenordner /data/OnionHEN (aydencharles/onionHEN
 * docs/arch.md). Die laufenden Programme heißen onion_daemon/onion_util/onion_elfldr (app/plattform_ps5.c PROG_IMMER "onion", prog_auch). */
/* NEU 1.8 (Rückmeldungen #1246 #1290 #1333 #1339 #1364 #1378 #1390, da_Chris86 09.12.2026 "was sagen die Protokolle"): nexHEN und
 * HyperHEN sind HENs wie etaHEN/onionHEN. Bis 1.7 fehlten sie hier - PS5 Cleanup schloss vor jedem Löschen den "nexHEN Daemon" (7 Meldungen,
 * auch mit 1.7), in #29 die Programme hyperhen_daemon/_mount/_util/_elfldr, obwohl nichts davon gewählt war. Programmdatei nexHEN-PS5.elf,
 * Datenordner /data/nexHEN (ItsJokerZz/nexHEN README), laufendes Programm "nexHEN Daemon"; HyperHEN: Datenordner /data/HyperHEN, Programme
 * hyperhen_*.elf (aus den Protokollen). PIZZA-HEN und AniketosHEN nicht: kein laufendes Programm in den Protokollen belegt (PIZZA-HENs
 * Hintergrundprogramm heißt nur util.elf - der Name würde Fremdes schützen). */
static const char *const LAUFEN_WEITER[] = { "elfldr", "kstuff", "etahen", "onionhen", "nexhen", "hyperhen", "byepervisor", "nanodns", "pldmgr", "ftpsrv", "zftpd", "klogsrv", NULL };   /* NEU 1.8: klogsrv (Kernel-Log) */
const char *const KERN_JAILBREAK_PROGRAMME[] = { "elfldr", "kstuff", "etahen", "onionhen", "nexhen", "hyperhen", "byepervisor", NULL };
static bool beginnt_ci(const char *s, const char *n) { return strncasecmp(s, n, strlen(n)) == 0; }
/* Codex-Prüfung 315: nicht der Name allein - eine Verknüpfung (gelöscht wird nur sie) oder eine Datendatei, die nur so heißt, beendet nichts.
 * Programm = echte Datei mit ELF-, SELF- oder etaHEN-Plugin-Kopf (wie die Rezept-Erkennung in kern_suche.c). */
static bool programm_kopf(kern *k, const char *p)
{
    const unsigned char *volatile d = NULL; volatile size_t dn = 0; volatile bool ok = false;
    VERSUCHE { const unsigned char *dd; size_t nn; ok = s_kopf(k->S, p, 16, &dd, &nn); d = dd; dn = nn; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
    if (!ok || dn < 4) return false;
    return (d[0] == 0x7F && d[1] == 'E' && d[2] == 'L' && d[3] == 'F') || (d[0] == 0x4F && d[1] == 0x15 && d[2] == 0x3D && d[3] == 0x1D)
        || (dn >= 13 && !memcmp((const void *)d, "etaHEN_PLUGIN", 13));
}
static dliste *liste_von(kern *k, const char *p)
{
    dliste *volatile dl = NULL;
    VERSUCHE { dl = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    return dl;
}
/* Welche der Programme LAUFEN_WEITER ist p (gewählt) - als Bits: das Programm selbst, sein ganzer Datenordner oder ein Ordner, in dem das
 * Programm liegt (bis 2 Ebenen tief, z. B. ein heruntergeladener Programmordner /user/data/pldmgr/payloads/repo/ftpsrv@abc mit ftpsrv.elf -
 * Codex-Prüfung 315). Verknüpfungen nie. Ein Durchgang für alle Namen. */
/* Codex-Prüfung 318: liegt p so, wie es die Löschschicht anfassen würde (zugriff.h "SITE ORT?": keine Verknüpfung, keine Einbindung auf dem Weg
 * und am Ziel)? Nur dann kann p zu einem gewählten Programm gehören - ein fremder, nachträglich eingehängter Ordner beendet nichts.
 * Nicht prüfbar: ebenso nicht (nicht gewählte Programme werden geschützt). */
static int ort_code(kern *k, const char *p)   /* 200 = in Ordnung, 451 = Verknüpfung/Einbindung (fremd), 452 = Einhängeliste nicht lesbar, sonst nicht prüfbar */
{
    volatile int c = 550;
    VERSUCHE { c = s_befehl(k->S, BEF_ORT_FRAGE, p).code; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); c = 550; } ENDE_VERSUCHE;
    return c;
}
static bool ort_echt(kern *k, const char *p) { return ort_code(k, p) == 200; }
/* NEU 1.1 (da_Chris86 15.11.2026 09:01, Bestandsaufnahme: /system_ex/app/LNCH00005 von Launcher5 blieb nach dem Löschen der Kachel): der
 * Startordner einer App in /system_ex/app - Homebrew-Programme legen dort ihre Kennung mit eboot.bin und sce_sys/param.json an (wie PS5
 * Cleanup PSCL00002, websrv/hbldr FAKE00000). Nur wenn erlaubt (nie NPXS, nie PSCL), mit eboot.bin und sce_sys/param.json, die genau diese
 * Kennung nennt, und nur ohne Verknüpfung/Einbindung ("SITE ORT?" = 200: ein eingehängtes Spiel von ShadowMount ist 451). Sonys Ordner
 * ohne Startprogramm (CUSA01780 Spotify: nur app.rif, Systemabbild) zählen nie. Nur lesen. */
/* Rückgabe (Codex-Prüfung 326): 1 = Startordner dieser App (löschbar), 0 = kein Startordner (oder nicht erlaubt), 2 = eingehängt/Verknüpfung
 * (z. B. ein Spiel von ShadowMount - gehört nicht der Kachel), -1 = sieht aus wie ein Startordner, ließ sich aber nicht sicher prüfen.
 * Fassung ohne Löschen (Simulation, "SITE ORT?" 502): wie 1, damit sie dasselbe anzeigt - gelöscht wird dort nie. */
int kern_app_startordner(kern *k, const char *p, const char *id)
{
    if (!h_m(p, "^/system_ex/app/[A-Z]{4}\\d{5}$") || h_m(p, "/(NPXS|PSCL)\\d{5}$") || !kern_erlaubt(k, p)) return 0;
    dliste *volatile in = NULL;
    const char *volatile pj = NULL;
    volatile int gibt = -1;   /* gibt es ihn gar nicht: kein Startordner (nichts zurückgeblieben) */
    VERSUCHE { gibt = s_existiert(k->S, p) ? 1 : 0; if (gibt) in = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); in = NULL; } ENDE_VERSUCHE;
    if (gibt == 0) return 0;
    if (!in) return -1;
    bool eboot = false, sys = false;
    for (int i = 0; i < in->n; i++) {
        if (in->e[i].ist_link) continue;
        if (!in->e[i].ist_ordner && h_gleich(in->e[i].name, "eboot.bin")) eboot = true;
        if (in->e[i].ist_ordner && h_gleich(in->e[i].name, "sce_sys")) sys = true;
    }
    if (!eboot || !sys) return 0;
    volatile int da = -1;   /* ohne param.json ist es kein Startordner einer App (z. B. ein Einhängeordner mit Resten) */
    VERSUCHE { da = s_existiert(k->S, VERB(k->a, p, "/sce_sys/param.json")) ? 1 : 0; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = -1; } ENDE_VERSUCHE;
    if (da <= 0) return da;
    VERSUCHE { pj = s_text(k->S, VERB(k->a, p, "/sce_sys/param.json")); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); pj = NULL; } ENDE_VERSUCHE;
    if (!pj || !pj[0]) return -1;
    if (!h_m((const char *)pj, VERB(k->a, "\"titleId\"\\s*:\\s*\"", id, "\""))) return 0;
    int o = ort_code(k, p);
    return (o == 200 || o == 502) ? 1 : o == 451 ? 2 : -1;
}
/* Codex-Prüfung 320: nicht prüfbar (z. B. ein privater Ordner, den die PS5 öffnet, der aber unbrauchbar ist) - dann nur die Namensregel ohne
 * hineinzuschauen: genau der ganze Datenordner /user/data/[homebrew/]<Name> eines dieser Programme. Fremd (Verknüpfung/Einbindung): nie. */
static bool jb_programm(const char *n) { for (int i = 0; KERN_JAILBREAK_PROGRAMME[i]; i++) if (!strcmp(n, KERN_JAILBREAK_PROGRAMME[i])) return true; return false; }
static unsigned nur_datenordner(const char *p, const datei *d)
{
    unsigned m = 0;
    if (!d || d->ist_link || !d->ist_ordner || strncmp(p, "/user/data/", 11)) return 0;
    const char *r = p + 11;
    if (beginnt_ci(r, "homebrew/")) r += 9;
    for (int w = 0; LAUFEN_WEITER[w]; w++) if (!strcasecmp(r, LAUFEN_WEITER[w])) m |= 1u << w;
    return m;
}
static unsigned programme_in(kern *k, const char *p, const datei *d, int tiefe)
{
    unsigned m = 0;
    if (!d || d->ist_link) return 0;
    if (d->ist_ordner && tiefe > 0 && !ort_echt(k, p)) return 0;   /* eingehängter Unterordner: nicht hineinschauen */
    const char *b = strrchr(p, '/'); b = b ? b + 1 : p;
    if (!d->ist_ordner) {
        for (int w = 0; LAUFEN_WEITER[w]; w++) if (beginnt_ci(b, LAUFEN_WEITER[w])) m |= 1u << w;
        /* NEU 1.3 (PS5-Test da_Chris86 22.11.2026: titan-core/payloads/kstuff-lite-v1.11.elf - "Ein Teil des Jailbreaks ist gewählt", obwohl
         * nur TITAN COREs mitgebrachte Kopie mitging): eine Jailbreak-Datei, die IN einem gewählten Ordner im Ordner eines anderen Programms
         * liegt (/user/data/<Programm>/..., <Programm> heißt nicht wie der Jailbreak), ist dessen Kopie - sie geht mit, der laufende Jailbreak
         * wird deswegen nicht beendet. Selbst gewählt (tiefe 0), im eigenen Ordner des Jailbreaks, direkt in homebrew/ oder außerhalb von
         * /user/data: wie bisher. */
        if (m && tiefe > 0 && !strncmp(p, "/user/data/", 11)) {
            const char *r = p + 11;
            if (beginnt_ci(r, "homebrew/")) r += 9;
            if (strchr(r, '/'))
                for (int w = 0; LAUFEN_WEITER[w]; w++)
                    if ((m & (1u << w)) && jb_programm(LAUFEN_WEITER[w]) && !beginnt_ci(r, LAUFEN_WEITER[w])) m &= ~(1u << w);
        }
        return m && programm_kopf(k, p) ? m : 0;
    }
    if (tiefe == 0 && !strncmp(p, "/user/data/", 11)) {                   /* sein ganzer Datenordner - NICHT etwas darin */
        const char *r = p + 11;
        if (beginnt_ci(r, "homebrew/")) r += 9;
        for (int w = 0; LAUFEN_WEITER[w]; w++) if (!strcasecmp(r, LAUFEN_WEITER[w])) m |= 1u << w;
    }
    if (tiefe >= 2) return m;
    dliste *dl = liste_von(k, p);
    for (int i = 0; dl && i < dl->n; i++) m |= programme_in(k, VERB(k->a, p, "/", dl->e[i].name), &dl->e[i], tiefe + 1);
    return m;
}
/* der Eintrag p, wie ihn sein Ordner führt (Datei, Ordner, Verknüpfung); NULL = gibt es nicht. Codex-Prüfung 316: jeder Elternordner wird
 * nur einmal gelesen (ordner: Merkliste für diesen Durchgang) - sonst bei 2000 gewählten Dateien in einem Ordner 2000 volle Listen */
static const datei *datei_von(kern *k, mtab *ordner, const char *p)
{
    const char *sl = strrchr(p, '/');
    if (!sl || sl == p) return NULL;
    const char *el = a_kopie_n(k->a, p, (size_t)(sl - p));
    dliste *dl;
    if (mt_hat(ordner, el)) dl = mt_hole(ordner, el);
    else { dl = liste_von(k, el); mt_setze(k->a, ordner, el, dl); }
    for (int i = 0; dl && i < dl->n; i++) if (!strcmp(dl->e[i].name, sl + 1)) return &dl->e[i];
    return NULL;
}
/* NEU 1.5 (da_Chris86 03.12.2026, Muxi und #731: beim Löschen nur von Bildern wurden kylin-core, ps5tm bzw. payload.elf beendet): die
 * nachgeladenen Programme (und ps4mount) werden vor dem Löschen nur beendet, wenn etwas gewählt ist, das ein Programm wieder anlegen oder
 * eingebunden haben kann - Spiele (ShadowMount, Kraken Mount melden sie sonst gleich wieder an), Apps, Sonstiges, Jailbreak. Spielstände,
 * Trophäen, Bilder und Videos löscht PS5 Cleanup über Sonys Listen und Dienste - dafür läuft alles weiter. false = nichts zu beenden. */
bool kern_programme_beenden_noetig(const pliste *gewaehlt)
{
    for (int i = 0; i < gewaehlt->n; i++) {
        const eintrag *f = gewaehlt->e[i];
        if (f->Art == ART_PROTOKOLL) continue;   /* Prüfung 653 B2: ein Protokoll legt kein Programm wieder an */
        if (f->Kat != 2 && f->Kat != 3 && f->Kat != 4) return true;
    }
    return false;
}
/* NEU 2.0 (Konsole .43, 28.12.2026 18:17: DRIVECLUB lag offen im Hintergrund - Trophäen gelöscht, der Spielstand blieb stehen). da_Chris86 18:23:
 * "wieso sagt PS5 Cleanup nicht, dass das Spiel geschlossen wird" - bis dahin wurde ein offenes Spiel nur geschlossen, wenn seine KACHEL gewählt
 * war. Jetzt gehören auch Spielstände (Kennung im Pfad) und Trophäen (Listen-Nummer -> Kachel, npbind.dat) zu ihrem Spiel; Aufnahmen nicht, die
 * löscht Sony auch bei offenem Spiel. */
static void titel_dazu(arena *a, sliste *ids, const char *id)
{
    if (!id || strlen(id) != 9 || !strncmp(id, "NPXS", 4) || !strncmp(id, "PSCL", 4)) return;
    for (int i = 0; i < ids->n; i++) if (!strcmp(ids->e[i], id)) return;
    sl_add(a, ids, a_kopie(a, id));
}
bool kern_npwr_installiert(kern *k, const char *np) { return mt_hat(&k->NPWR_KACHEL, np) || mt_hat(&k->NPWR_ALLE, np); }
void kern_titel_aus_pfad(kern *k, arena *a, int kat, const char *p, sliste *ids)
{
    if (!p) return;
    if (kat == 3) {
        htreffer m = h_mt(a, p, "(NPWR\\d{5}_\\d{2})");
        if (m.ok && mt_hat(&k->NPWR_KACHEL, m.gr[1])) titel_dazu(a, ids, (const char *)mt_hole(&k->NPWR_KACHEL, m.gr[1]));
        if (m.ok && mt_hat(&k->NPWR_ALLE, m.gr[1])) { sliste l = r_split(a, (const char *)mt_hole(&k->NPWR_ALLE, m.gr[1]), ","); for (int i = 0; i < l.n; i++) titel_dazu(a, ids, l.e[i]); }
        return;
    }
    if (kat != 1 && kat != 2 && kat != 6) return;
    htreffer m = h_mt(a, p, "(?<![A-Z])(?!NP(?:XS|WR)\\d)([A-Z]{4}\\d{5})(?!\\d)");
    if (m.ok) titel_dazu(a, ids, m.gr[1]);
}
void kern_titel_sammeln(kern *k, arena *a, const eintrag *f, sliste *ids)
{
    titel_dazu(a, ids, f->KachelId);
    if (f->Kat == 2 || f->Kat == 3) for (int j = 0; j < f->Pfade.n; j++) kern_titel_aus_pfad(k, a, f->Kat, f->Pfade.e[j], ids);
}
/* Prüfung 765 P1: eine Kennung an eine Liste "CUSA00003,PPSA01234" hängen, wenn sie noch passt - benutzt von der PS5-Schicht UND vom Test. Vorher
 * rechnete jede Seite selbst: bei genau einem Titel galt er als "passt nicht" und das offene Spiel wurde nie gemeldet */
bool kern_titel_an(char *aus, size_t max, const char *id)
{
    size_t g = strlen(aus), l = strlen(id), k = g ? 1 : 0;
    if (g + k + l + 1 > max) return false;
    if (k) aus[g] = ',';
    memcpy(aus + g + k, id, l + 1); return true;
}
sliste kern_titel_offen(kern *k, arena *a, const sliste *ids)
{
    sliste o = {0}; k->TITEL_UNKLAR = false;
    if (!ids->n) return o;
    if (zugriff_titel_offen) {
        const char *l = sl_join(a, ids, ","); size_t g = strlen(l) + 1; char *b = a_hole(a, g); b[0] = 0;   /* mehr als alle gefragten Titel kann nicht offen sein */
        const int r = zugriff_titel_offen(l, b, g);
        if (r > 0 && b[0]) o = r_split(a, b, ",");
        /* Prüfung 766 P3-3: nie still - dann gilt, was vor 2.0 galt (Sonys eigene Antwort "in Benutzung"/"geöffnet") */
        if (r < 0) k->TITEL_UNKLAR = true;
        if (r < 0) kern_melde(k, TP("Offene Spiele: die Liste der laufenden Programme war nicht lesbar – nicht geprüft.", "Open games: the list of running programs could not be read – not checked."));
        return o;
    }
    for (int i = 0; i < ids->n; i++) {   /* ohne Programmliste (Test am PC): die Einbindung fragen */
        volatile int c = 0;
        VERSUCHE { c = s_befehl(k->S, BEF_LAEUFT_FRAGE, ids->e[i]).code; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); c = 0; } ENDE_VERSUCHE;
        if (c == 200) sl_add(a, &o, ids->e[i]);
        else if (c == 502) break;            /* hier nicht feststellbar */
    }
    return o;
}
const char *kern_titel_name(kern *k, arena *a, const char *id)
{
    FUER_ALLE(f) if (f->KachelId && !strcmp(f->KachelId, id) && (f->Teil == NULL || !strcmp(f->Teil, "Spiel"))) { const char *n = kern_name(a, f); if (n && n[0]) return n; }
    { const char *n = kern_name_zu_kennung(k, a, id); if (n && n[0]) return n; }   /* ohne Nachschauen gibt es keine Einträge - sonst stünde nur die Kennung da */
    return id;
}
const char *kern_titel_namen(kern *k, arena *a, const sliste *ids)
{
    sliste n = {0};
    for (int i = 0; i < ids->n && i < 5; i++) sl_add(a, &n, kern_titel_name(k, a, ids->e[i]));
    return VERB(a, sl_join(a, &n, ", "), ids->n > 5 ? " …" : "");
}
const char *kern_laufende_gewaehlt(kern *k)
{
    static char l[160];
    unsigned m = 0;
    mtab ordner = mt_neu(false);   /* Pfade: Groß/klein zählt */
    /* pldmgr wie bis 1.0.10: seine Kachel PLDM00001 oder etwas in /user/data/pldmgr - Codex-Prüfung 319 (1): dieses Etwas nur, wenn es an seinem
     * Ort liegt (ort_echt), sonst beendete ein fremder, dort eingehängter Ordner den ungewählten Payload Manager */
    bool pldm_echt = false;
    for (int i = 0; i < k->Funde.n; i++) {
        const eintrag *f = k->Funde.e[i];
        if (!f->Wahl) continue;
        if (f->KachelId && !strcmp(f->KachelId, "PLDM00001")) pldm_echt = true;
        for (int j = 0; j < f->Pfade.n; j++) {
            /* Codex-Prüfung 317/318: steckt auf dem Weg eine Verknüpfung oder Einbindung oder ist der Pfad selbst eingehängt, zeigt er woanders
             * hin (gelöscht würde dort nichts) - dann gehört er zu keinem Programm. Dieselbe Prüfung wie die Löschschicht (ort_echt). */
            const char *pj = f->Pfade.e[j];
            int oc = ort_code(k, pj);
            if (oc == 451 || oc == 452) continue;                                     /* fremd oder Einhängeliste nicht lesbar: nie */
            if (oc != 200) { m |= nur_datenordner(pj, datei_von(k, &ordner, pj)); continue; }   /* nicht prüfbar: nur der Name */
            m |= programme_in(k, pj, datei_von(k, &ordner, pj), 0);
            /* NEU 1.5 (PS5-Test da_Chris86 03.12.2026: nach dem Löschen einzelner Payloads lief der Payload Manager nicht mehr - "es sollten
             * doch 4 Dienste weiterlaufen, soweit nicht angewählt"): einzelne Payloads in seinem Ordner payloads/ beenden ihn nicht mehr, er legt
             * sie nicht wieder an. Beendet wird er bei seiner Kachel, seinem ganzen Ordner oder seinen eigenen Dateien darin. Liegt in einem
             * gewählten Payload das Programm eines laufenden Dienstes (ftpsrv, nanodns ...), wird weiter dieser Dienst beendet (programme_in). */
            if (!strncmp(pj, "/user/data/pldmgr", 17) && (pj[17] == 0 || (pj[17] == '/' && strcmp(pj + 17, "/payloads") != 0 && strncmp(pj + 17, "/payloads/", 10) != 0))) pldm_echt = true;
        }
    }
    l[0] = 0;
    for (int w = 0; LAUFEN_WEITER[w]; w++) {
        bool ja = (m & (1u << w)) || (!strcmp(LAUFEN_WEITER[w], "pldmgr") && pldm_echt);
        if (ja) { strcat(l, LAUFEN_WEITER[w]); strcat(l, ","); }
    }
    return l;
}
/* Codex-Prüfung 316: aus der schon ermittelten Liste - nicht die ganze Ermittlung ein zweites Mal */
bool kern_jailbreak_in(const char *l)
{
    for (int i = 0; l && KERN_JAILBREAK_PROGRAMME[i]; i++) { char t[24]; snprintf(t, sizeof t, "%s,", KERN_JAILBREAK_PROGRAMME[i]); if (strstr(l, t)) return true; }
    return false;
}
bool kern_db_sicherung(const eintrag *f)
{
    const char *t = f->TextBasis ? f->TextBasis : f->Text;
    return t && (strstr(t, "Sicherung von Sonys App-Datenbank") || strstr(t, "Backup of Sony's app database")
                 || strstr(t, T("Sicherung von Sonys App-Datenbank", "Backup of Sony's app database")));   /* 1.5: auch es/pt */
}
bool kern_selbst_hochgeladen(const eintrag *f)
{
    if (f->Kachel || f->PfadeBasis.n == 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!h_m(f->PfadeBasis.e[j], "^/user/data/[^/]+/payloads/local/[^/]+(?:/|$)")) return false;
    return true;
}
static int art_von(kern *k, const eintrag *f)
{
    if (!f->KatHer) return art_von_kat(k, f, f->Kat);
    int a = art_von_kat(k, f, f->KatHer);
    /* NEU 1.0.7 (PS5-Test 03.11.2026): eine Punkt-Datei direkt auf einem Speicher, die laut Programm einer Kachel gehört (.orbit-drive von
     * Orbit Store), ist eine Markierung des Tools - kein "neu herunterladen" */
    if (a == ART_DATEI && f->ToolKachel && f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], "^/mnt/(ext\\d+|usb\\d+)/\\.[^/]+$")
        && !h_m(f->PfadeBasis.e[0], "(?i)\\.(elf|self|bin|pkg)$")) return ART_TOOL_DATEN;
    return (a == ART_UNBEKANNT) ? art_von_kat(k, f, 6) : a;
}
static bool alte_sicherung(const eintrag *f)   /* ps5cleanup_db_… (kern_suche.c alte_sicherungen_zusammen) */
{
    if (f->PfadeBasis.n == 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!h_m(f->PfadeBasis.e[j], "/ps5cleanup_db_[^/]*$")) return false;
    return true;
}
static bool protokoll_datei(const eintrag *f)   /* NEU 1.0.8: ps5cleanup_protokoll_2026-11-07_120028.txt (bis hier "neu herunterladen") */
{
    if (f->PfadeBasis.n == 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!h_m(f->PfadeBasis.e[j], "/ps5cleanup_((protokoll|log)_[^/]*\\.txt|merkliste\\.(txt|neu))$")) return false;   /* 1.9: auch die Merkliste fürs Programmlesen */
    return true;
}
/* NEU 1.0.8 (PS5-Test 07.11.2026 22:53): was in einem Ordner liegt, den die Konsole auf ein USB-Laufwerk kopiert hat (kern_suche.c
 * usb_kopie_markieren) - "Screenshots und Videos", "Spielstände und Datensicherung" ... */
static const char *usb_kopie_was(arena *a, const eintrag *f)
{
    const char *w[4]; int n = 0;
    if (f->UsbKopie & USB_KOPIE_AUFNAHMEN) { w[n++] = T("Screenshots", "screenshots"); w[n++] = T("Videos", "videos"); }
    if (f->UsbKopie & USB_KOPIE_SPIELSTAENDE) w[n++] = T("Spielstände", "saved data");
    if (f->UsbKopie & USB_KOPIE_SICHERUNG) w[n++] = T("Datensicherung", "backup");
    if (n == 0) return T("Kopien von der Konsole", "copies from the console");
    const char *s = w[0];
    for (int i = 1; i < n; i++) s = VERB(a, s, i == n - 1 ? T(" und ", " and ") : ", ", w[i]);
    return s;
}
/* NEU 1.8 (da_Chris86 09.12.2026 15:27/15:33): die Startliste der Autoloader - ps5_autoloader oder ps5_autoloader_<App> (bdjb, Kennung der
 * Einstiegs-App) in /data, oben auf einem USB-Laufwerk oder auf der M.2 (Suchorte laut README itsPLK/ps5-unified-autoloader). Gehört zu
 * keinem Jailbreak: steht für sich unter Sonstiges, gelb wie Tool-Daten, geht bei "Alles bereinigen" mit (außer auf dem USB-Stick). */
static bool autoload_liste(const eintrag *f)
{
    if (f->PfadeBasis.n != 1 || f->Jailbreak || f->ToolKachel || f->Begleit) return false;
    return h_m(f->PfadeBasis.e[0], "^(/user/data|/mnt/(usb|ext)\\d+)/ps5_autoloader(_[A-Za-z0-9]+)?$");
}
static int art_von_kat(kern *k, const eintrag *f, int kat)
{
    if (f->SmDatei) return f->Jailbreak ? ART_JAILBREAK : ART_SM_DATEI;
    /* NEU 1.0.8 (Befund 14): "kat" statt f->Kat - eine Programmdatei, die unter die Kachel eines Jailbreak-Einstiegs gezogen wurde
     * (webkit-autoloader-installer.elf unter WebKit Autoloader), ist selbst kein Einstieg */
    if (f->Jailbreak || (kat == 7)) return ART_JAILBREAK;
    if (f->DbKopie) return ART_TOOL_DATEN_WICHTIG;   /* NEU 2.0 (E-3012-03): rot, auch bei einem Programm mit Kachel - sonst ginge sie bei "Alles bereinigen" ungenannt mit (Prüfung 787 P2) */
    if (f->PlNurListe) return ART_REST;   /* NEU 1.0.10 (20:06): nur ein Eintrag in Playdens Liste - nichts geht verloren */
    if (f->PkgArt) return ART_PAKET_DATEI;   /* NEU 1.0.8 (Befund 12): PKG-Datei, egal unter welchem Spiel */
    if (f->StoreTeil) return f->StoreTeil == STORE_FASSUNG ? ART_STORE_FASSUNG : ART_REST;   /* NEU 1.0.9 (#145): ProsperoStore */
    const char *t = ohne_ort(f);
    if (f->Teil) {
        if (!strcmp(f->Teil, "Spiel")) return f->Kat == 6 ? ART_APP : ART_SPIEL;
        if (!strcmp(f->Teil, "Update")) return ART_UPDATE;
        if (!strcmp(f->Teil, "DLC")) return ART_DLC;
    }
    if (f->PlImport) return ART_SPIEL_SICHERUNG;   /* NEU 2.1 (F-135, Test an der .24 am 2.1.2027): hieß "neu herunterladen" */
    if (playden_import_rest(f)) return ART_TOOL_DATEN_WICHTIG;   /* NEU 2.1 (F-136) */
    if (spiel_sicherung(f)) return ART_SPIEL_SICHERUNG;
    if (gepacktes_spiel(f)) return ART_ABBILD;
    if (alte_sicherung(f)) return ART_ALTE_SICHERUNG;
    if (f->UsbKopie) return ART_USB_KOPIE;   /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53) */
    if (protokoll_datei(f)) return ART_PROTOKOLL;   /* NEU 1.0.8 (07.11.2026) */
    if (autoload_liste(f)) return ART_TOOL_DATEN;   /* NEU 1.8: Startliste der Autoloader (Texte: autoload_liste in kern_folge ...) */
    /* NEU 1.0.10 (da_Chris86 12.11.2026): Spielstände und Windows-Umgebung eines Playden-Spiels (kern_suche.c playden_spiele) - rot wie
     * eigene Sicherungen eines Tools (nicht ART_SPIELSTAND: das sind keine Spielstände in Sonys Liste, nichts dort auszutragen) */
    if ((f->PlSpst || playden_spielstand(t))) return ART_TOOL_DATEN_WICHTIG;
    switch (kat) {
    case 1:
        if (f->Quelle && f->Quelle[0]) return ART_SM_KACHEL;
        if (hat(t, " - ShadowMount-Spiel", " - ShadowMount game")) return ART_SM_KACHEL;   /* Spieldatei gehört mehreren Kacheln: nur die Kachel */
        if (hat(t, " - ShadowMount: ", " - ShadowMount: ") || strstr(t, " - ShadowMount: ")) return ART_SM_TOT;   /* Prüfung 644: übersetzt (fr "ShadowMount : ") und fest */
        return ART_ABBILD;
    case 2: return ART_SPIELSTAND;
    case 3:
        if (f->Paket) return ART_TR_LISTE;
        if (beg(t, "Trophäen-Liste: ", "Trophy list: ")) return ART_TR_LISTE_REST;
        if (beg(t, "Trophäen-Fortschritt: ", "Trophy progress: ")) return ART_TR_FORTSCHRITT;
        if (beg(t, "Trophäen-Gesamtzähler", "Trophy totals")) return ART_TR_ZAEHLER;
        return ART_TR_DATEN;
    case 4:
        if (beg(t, "Aufnahmen von ", "Captures of ")) return ART_AUFNAHMEN;
        if (beg(t, "Unfertige Aufnahme", "Unfinished capture")) return ART_AUFNAHME_UNFERTIG;
        if (beg(t, "Vorschaubilder ohne Aufnahme", "Thumbnails without capture") || beg(t, "Leere Aufnahme-Zwischenordner", "Empty capture temp folders")) return ART_GALERIE_REST;
        return ART_GALERIE_SONST;
    case 6: {
        if (f->Kachel && beg(t, "Tool-Kachel: ", "Tool tile: ")) return ART_TOOL_KACHEL;
        if (!f->Kachel && beg(t, "Sicherung von Sonys App-Datenbank", "Backup of Sony's app database")) return f->ToolKachel ? ART_ALTE_SICHERUNG : ART_TOOL_DATEN_WICHTIG;   /* Prüfung 823 P3-5: wie unter Sonstiges */
        if (f->Kachel && beg(t, "Kachel ohne Dateien: ", "Tile without files: ")) return ART_REST;   /* NEU 1.0.10 (23:43): unter Apps, nichts geht verloren */
        /* NEU 1.3 (da_Chris86 22.11.2026 09:51): Reste eines Programms unter Apps, bei denen nichts verloren geht - nur leere Ordner (NurLeer,
         * gelöscht nur leer) und die ps4mount-Daten einer nicht mehr installierten App (vorher unter Sonstiges, dort auch schon Rest) */
        if (f->NurLeer) return ART_REST;
        if (beg(t, "ps4mount – Daten einer nicht mehr installierten App", "ps4mount – data of an app that is no longer installed")) return ART_REST;
        arena *a = arena_neu();
        const char *o = daten_ordner(a, f);
        int r = ART_DATEI;
        if (f->SammelName) r = ART_TOOL_DATEN;   /* NEU 1.6 (Prüfung 629): mehrere Dateien eines Programms - nicht nach der ersten (ps5-peek.bin) */
        else if (o && !h_m(o, "(?i)\\.(elf|bin|pkg)$")) r = wichtig_was(o) ? ART_TOOL_DATEN_WICHTIG : ART_TOOL_DATEN;
        else if (f->PfadeBasis.n > 0 && h_m(f->PfadeBasis.e[0], "(?i)\\.pkg$")) r = ART_PAKET_DATEI;
        if (r == ART_DATEI && hat(t, "  (ohne PKG-Dateien)", "  (without PKG files)")) r = ART_UNBEKANNT;   /* 1.0.10 (Codex-Prüfung 167): wie unter Sonstiges */
        arena_frei(a);
        return r;
    }
    case 5: {
        if (beg(t, "Fake-Lizenz: ", "Fake license: ")) return ART_FAKE_LIZENZ;
        if (beg(t, "App-Daten ohne installierte App: ", "App data without installed app: ")) return ART_APP_DATEN;
        if (beg(t, "Update ohne Spiel: ", "Update without game: ") || beg(t, "Zusatzinhalt: ", "Add-on: ") || beg(t, "Zusatzinhalt-Infos: ", "Add-on info: ")
            || beg(t, "Reste: ", "Leftovers: ") || beg(t, "Leere Kachel (Schloss): ", "Empty tile (lock icon): ") || beg(t, "Kachel ohne Dateien: ", "Tile without files: ") || beg(t, "Share-Einstellungen alter Spiele", "Share settings of old games")
            || beg(t, "Kachelbilder von ", "Tile images of ") || beg(t, "Kachelbilder: ", "Tile images: ")   /* 27.12.2026: Bilder eines Spiels, das weg ist - hieß "neu herunterladen" */
            || beg(t, "Trophäen-Statistik ohne Fortschritt", "Trophy statistics without progress")   /* F-064: hieß "neu herunterladen" */
            || beg(t, "Store-Bildercache", "Store image cache") || beg(t, "Temporäre Dateien", "Temporary files") || beg(t, "Fehlerberichte", "Error reports")
            || beg(t, "Infos zu Spielen auf USB-Platten", "Info on games on USB drives") || beg(t, "Notizen zum Cloud-Abgleich ohne Spielstand (", "Cloud sync notes without saved data (")
            || beg(t, "Notiz zum Cloud-Abgleich", "Cloud sync note") || beg(t, "Share-Einstellungen", "Sharing settings") || beg(t, "Infos von einer USB-Platte", "Info from a USB drive")   /* 29.12.2026 (.44): hieß "neu herunterladen" */ || beg(t, "Rest einer früheren Aufräumaktion", "Leftover from an earlier cleanup")
            || hat(t, "  (leerer Ordner)", "  (empty folder)") || hat(t, "  (Verknüpfung, nur sie wird gelöscht)", "  (symlink, only the link is deleted)"))
            return ART_REST;
        /* 1.0.10 (da_Chris86 12.11.2026 06:48: "neu herunterladen" passte nicht): Web-Zwischenspeicher kommt von selbst wieder, ps4mount-Daten
         * einer gelöschten App sind ein Rest - nichts geht verloren; die Sicherung, die ein Tool neben Sonys App-Datenbank legt, ist seine */
        if (beg(t, "Web-Zwischenspeicher", "web cache") || beg(t, "ps4mount-Daten einer nicht mehr installierten App", "ps4mount data of an app that is no longer installed"))
            return ART_REST;
        /* NEU 1.0.10 (da_Chris86 13.11.2026 00:34, TabShifter: "nicht die .elf datei automatisch mit markieren sondern die backup daten"):
         * steht die Sicherung unter der Kachel ihres Programms, gehört sie zu ihm und wird mit ihm nicht mehr gebraucht - zurückgespielt würde
         * sie einen alten Stand von Sonys App-Liste herstellen. Darum gelb wie eine alte Sicherung: der Haken auf den Block nimmt sie mit.
         * Ohne Kachel (Programm unbekannt) bleibt sie rot und nur einzeln wählbar. */
        if (beg(t, "Sicherung von Sonys App-Datenbank", "Backup of Sony's app database")) return f->ToolKachel ? ART_ALTE_SICHERUNG : ART_TOOL_DATEN_WICHTIG;
        /* ps4mount-Daten einer installierten App: die Verwaltung des Tools für dieses Spiel - ps4mount richtet sie neu ein (da_Chris86 12.11.2026 08:56) */
        if (beg(t, "ps4mount-Daten: ", "ps4mount data: ")) return ART_TOOL_DATEN;
        if (f->PfadeBasis.n > 0 && h_m(f->PfadeBasis.e[0], "(?i)\\.pkg$")) return ART_PAKET_DATEI;
        if (f->PfadeBasis.n > 0 && h_m(f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/[^/]+$")) return ART_UNBEKANNT;   /* Codex-Prüfung 85: auch der Rest ohne PKG-Dateien */
        /* 1.0.10 (da_Chris86 12.11.2026 17:04, Bild von 1.0.9: "ps4 (ohne PKG-Dateien)" hieß "neu herunterladen"): was neben PKG-Dateien
         * liegt (Bilder, Notizen, Archive), ist meist deins - nichts zum neu Herunterladen, sondern Inhalt unklar */
        if (hat(t, "  (ohne PKG-Dateien)", "  (without PKG files)")) return ART_UNBEKANNT;
        /* NEU 1.6 (PS5-Test da_Chris86 07.12.2026): der Rest eines backports-Ordners (Parkordner wie sein "t") ist Inhalt unklar */
        if (hat(t, "  (ohne die Backports der Spiele)", "  (without the games' backports)")) return ART_UNBEKANNT;
        /* NEU 1.5 (Bild von Muxi 03.12.2026: auf dem USB-Laufwerk standen FOUND.000 und ein leerer Ordner Kraken-Games als "neu herunterladen"):
         * was auf dem USB-Laufwerk liegt und PS5 Cleanup nicht kennt, hat der Nutzer selbst dorthin gelegt - nichts zum neu Herunterladen,
         * sondern Inhalt unklar (einzeln wählbar, wie fremde Ordner in /data) */
        if (f->Ort == ORT_USB_LAUFWERK) return ART_UNBEKANNT;
        return ART_DATEI;
    }
    }
    (void)k;
    return ART_SONST;
}

/* NEU 1.5 (Muxi, Codex-Prüfung 600 P2): ShadowMount-Kachel, zu der Update/Zusatzinhalte gehören - ShadowMount legt die Kachel wieder an, Update
 * und Zusatzinhalte aber nicht (Sonys Deinstallation der Kachel nimmt sie mit). Dann ist es nicht "kommt wieder / nichts geht verloren". */
static bool sm_zusatz(const eintrag *f)
{
    if (f->Art != ART_SM_KACHEL && f->Art != ART_SM_TOT) return false;
    for (int i = 0; i < f->PfadeBasis.n; i++) {
        const char *p = f->PfadeBasis.e[i];
        if (txt_beginnt(p, "/user/addcont/") || txt_beginnt(p, "/user/patch/") || txt_beginnt(p, "/user/appmeta/addcont/") || txt_beginnt(p, "/user/appmeta/external/addcont/")) return true;
    }
    return false;
}
int kern_ampel(const eintrag *f)
{
    if (sm_zusatz(f)) return AMPEL_ROT;   /* NEU 1.5 (Muxi) */
    if (f->PkgOffen) return AMPEL_ROT;   /* Codex-Prüfung 90: Ordner kann PKG-Dateien enthalten - wie eine PKG-Datei */
    if (f->KrakenId) return AMPEL_ROT;   /* NEU 1.3: Spieldatei eines Kraken-Spiels - das Spiel selbst */
    if (playden_starter(f)) return AMPEL_GELB;
    if (f->SonyKachel) return AMPEL_GELB;   /* E-2712-24 */
    if (f->AufnRest) return AMPEL_GRUEN;   /* R-A3/D-8 (30.12.2026): Begleitdateien und Vorschaubilder ohne ihre Aufnahme - "nichts geht verloren", darum grün (war rot); gewählt werden sie wie in 1.9 nur einzeln (f->Rot) */
    if (f->Achtung) return AMPEL_GELB;   /* NEU 1.9 (GitHub #9): Store-Bildercache, USB-Infos - ohne PSN fehlen womöglich Kachelbilder */
    if (f->Art == ART_TR_ZAEHLER && f->Ps4TrSpiele > 0) return AMPEL_ROT;   /* NEU 1.9: geht nur mit dem Fortschritt aller PS4-Spiele des Kontos */
    switch (f->Art) {
    case ART_SM_KACHEL: case ART_SM_TOT: case ART_TR_LISTE_REST: case ART_GALERIE_REST: case ART_REST:
        return AMPEL_GRUEN;
    case ART_SM_DATEI: case ART_ABBILD: case ART_SPIELSTAND: case ART_TR_FORTSCHRITT: case ART_TR_DATEN: case ART_AUFNAHMEN:
    case ART_GALERIE_SONST: case ART_TOOL_DATEN_WICHTIG: case ART_SPIEL_SICHERUNG: case ART_JAILBREAK:
    case ART_USB_KOPIE:   /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53): eigene Daten auf dem USB-Laufwerk */
    case ART_STORE_FASSUNG:   /* NEU 1.0.9 (#145): vorige Fassung einer App samt den Dateien darin */
        return AMPEL_ROT;
    case ART_PAKET_DATEI:   /* NEU 1.0.8 (Befund 12, Entscheidung da_Chris86 06.11.2026): eine PKG-Datei ist danach endgültig weg */
        return AMPEL_ROT;
    default:
        return AMPEL_GELB;
    }
}

/* NEU 1.0.7 (PS5-Test 03.11.2026: /data/PCSX2 von PS5SX2 hat die PS2-Speicherkarten Mcd001.ps2/Mcd002.ps2, /data/prosperoeden die
 * Ordner roms, keys und user - beides stand als "Einstellungen ... startet mit Grundeinstellungen" da): ein Daten-Ordner, in dem direkt
 * ein nicht leerer Ordner wie roms, saves, savedata, memcards, keys, games, backups liegt oder eine Speicherkarten-/Spielstand-Datei
 * (.ps2 .mcd .mcr .srm .sav), enthält vermutlich eigene Spiele oder Spielstände - rot, nur einzeln, mit Hinweis. Allgemein für jedes
 * Tool (Emulatoren legen so etwas an), keine Namensliste. Nur lesen, nur die oberste Ebene. */
/* NEU 1.7 (da_Chris86 08.12.2026 21:53 "3 ja"; Hinweis von Strongt1me zu PS5 Medic und Cooling Center: Backups, savexport/, disc/): Namen
 * von Unterordnern, die vermutlich Unersetzliches enthalten - an EINER Stelle für beide Prüfungen. Rot heißt: "endgültig
 * weg" und nur einzeln wählbar (nicht mit dem Block-Haken der App), angeboten wird er weiterhin (da_Chris86: PS5 Cleanup bietet an,
 * der Nutzer entscheidet). Prüfung 649: "disc" NICHT - beim Cooling Center liegt in disc/ nur settings.json (33 Byte). */
/* WICHTIG_ORDNER_RX steht seit 1.9 in kern.h (auch kern_suche.c datenordner_aufteilen) */
/* NEU 2.1 (F-138, Durchsicht der Nutzer-Protokolle am 2.1.2027, #3654 und #3794): Bei RPCS3 liegen die Spielstände unter dev_hdd0/home/<Nr>/savedata, bei ProsperoEden
 * unter user/nand/user/save, bei anderen Emulatoren in Dateien (.qcow2, .gci). Die Prüfung oben sah nur die oberste Ebene, und seit 1.9 steht der Sammelordner "games"
 * für sich - der Rest hieß "Einstellungen - neu einrichten" und ging mit dem Haken auf die App mit. Gesucht wird der Name, nicht die App: höchstens TIEF_MAX Ebenen und
 * TIEF_LISTEN Ordnerlisten, nur was zum Eintrag gehört, nur nicht leere Ordner. Ist die Grenze erreicht, bleibt es wie bisher. */
static bool ohne_inhalt(kern *k, const char *p, int tiefe, int *rest);
#define TIEF_RX "^(saves?|save_?data|save_?games?|save_?states?|memcards?|memory ?cards?|nintendo 3ds)$"
#define TIEF_DATEI_RX "\\.(ps2|mcd|mcr|srm|sav|gci|dsv|qcow2)$"
#define TIEF_AUS_RX "^(dev_flash\\d*|.*cache.*|shaders?|logs?|assets|icons?|textures?|node_modules|sce_module|sce_sys)$"
#define TIEF_MAX 4
#define TIEF_LISTEN 150
#define TIEF_INHALT 200
#define TIEF_GESAMT 6000   /* über alle Einträge eines Nachschauens (Prüfung 822, Frage 3) */
#define TIEF_VORN_RX "^(home|users?|nand|psp|sdmc|data|profiles?|dev_hdd0|\\d{8})$"
static int tief_gelesen;
static int im_eintrag(const eintrag *f, const char *q)   /* 2 = q gehört zum Eintrag, 1 = weiter unten liegt etwas davon, 0 = nein */
{
    size_t nq = strlen(q); int r = 0;
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        const char *b = f->PfadeBasis.e[j]; size_t nb = strlen(b);
        if (!strncmp(q, b, nb) && (q[nb] == 0 || q[nb] == '/')) return 2;
        if (!strncmp(b, q, nq) && b[nq] == '/') r = 1;
    }
    return r;
}
static const char *eigener_stand(kern *k, const eintrag *f, const char *wurzel, bool oben_alles)   /* gefundener Name ab wurzel, sonst NULL */
{
    arena *a = arena_neu(); sliste jetzt = {0}; sl_add(a, &jetzt, wurzel); int rest = oben_alles ? 60 : TIEF_LISTEN; const char *volatile fund = NULL;
    for (int t = 0; t <= TIEF_MAX && jetzt.n > 0 && !fund; t++) {
        sliste dann = {0}, hinten = {0};   /* Ordner, in denen Emulatoren ihre Spielstände haben, zuerst - dann reicht das Budget auch bei Hunderten anderer Ordner */
        for (int i = 0; i < jetzt.n && !fund && --rest >= 0 && ++tief_gelesen <= TIEF_GESAMT; i++) {
            dliste *volatile dl = NULL;
            VERSUCHE { dl = s_liste(k->S, jetzt.e[i], false); } FANGE { if (ausn_art == AUSN_ABBRUCH) { arena_frei(a); WEITERWERFEN(); } dl = NULL; } ENDE_VERSUCHE;
            for (int j = 0; dl && j < dl->n && !fund; j++) {
                const datei *d = &dl->e[j];
                if (d->ist_link || !strcmp(d->name, ".") || !strcmp(d->name, "..")) continue;
                const char *q = VERB(a, jetzt.e[i], "/", d->name); int drin = im_eintrag(f, q);
                if (!drin) continue;
                if (!d->ist_ordner) {
                    if (drin != 2 || !h_m(d->name, TIEF_DATEI_RX)) continue;
                    volatile bool inhalt = false;
                    VERSUCHE { inhalt = S_GR(k->S, q, d) != 0; } FANGE { arena_frei(a); WEITERWERFEN(); } ENDE_VERSUCHE;
                    if (inhalt) fund = a_kopie(k->a, q + strlen(wurzel) + 1);
                    continue;
                }
                if (drin == 2 && (h_m(d->name, TIEF_RX) || (t == 0 && oben_alles && h_m(d->name, WICHTIG_ORDNER_RX)))) {
                    int n = TIEF_INHALT; volatile bool leer = true;
                    VERSUCHE { leer = ohne_inhalt(k, q, 1, &n); } FANGE { arena_frei(a); WEITERWERFEN(); } ENDE_VERSUCHE;
                    if (!leer) fund = a_kopie(k->a, q + strlen(wurzel) + 1);
                    continue;
                }
                if (t < TIEF_MAX && !h_m(d->name, TIEF_AUS_RX)) sl_add(a, h_m(d->name, TIEF_VORN_RX) ? &dann : &hinten, q);
            }
        }
        sl_add_alle(a, &dann, &hinten); jetzt = dann;
    }
    arena_frei(a);
    return fund;
}
/* Prüfung 823 P1-1: Ordner oder Datei sagt die Liste des Ordners darüber, nicht der Name ("PCSX2.bak" ist ein Ordner). Die Liste ist beim Nachschauen schon gelesen */
static bool wirklich_ordner(kern *k, const char *p)
{
    const char *s = strrchr(p, '/'); if (!s || s == p) return false;
    arena *a = arena_neu(); volatile bool ja = false;
    VERSUCHE { dliste *dl = s_liste(k->S, a_kopie_n(a, p, (size_t)(s - p)), false);
               for (int i = 0; dl && i < dl->n && !ja; i++) ja = dl->e[i].ist_ordner && !dl->e[i].ist_link && !strcmp(dl->e[i].name, s + 1); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) { arena_frei(a); WEITERWERFEN(); } ja = false; } ENDE_VERSUCHE;
    arena_frei(a); return ja;
}
/* Prüfung 823 P1-2: ein entpacktes Spiel, das noch kein Programm eingebunden hat (kein Name mit Kennung, keine Kachel). Bekanntes Homebrew bleibt "neu herunterladen" */
static bool spiel_im_ordner(kern *k, const char *p)
{
    static const char *const N[] = { "/sce_sys/param.json", "/sce_sys/param.sfo" };
    for (int i = 0; i < 2; i++) {
        const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool da = false;
        VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; const char *q = VERB(k->a, p, N[i]); if (s_existiert(k->S, q)) { da = true; if (s_kopf(k->S, q, 65536, &dd, &nn)) { d = dd; n = nn; } } }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
        if (!da) continue;
        for (size_t j = 0; d && j + 9 <= n; j++) {
            const unsigned char *c = d + j; bool id = true;
            for (int z = 0; z < 9 && id; z++) id = z < 4 ? c[z] >= 'A' && c[z] <= 'Z' : c[z] >= '0' && c[z] <= '9';
            if (id) return h_m(a_kopie_n(k->a, (const char *)c, 9), "^(?-i)(PPSA|CUSA|PC[AJK]S|PL[AJ][SM]|EL[AJ][SM])\\d{5}$") && !kern_titel_homebrew(a_kopie_n(k->a, (const char *)c, 9));   /* Prüfung 825 P3-3: andere Kennungen haben nur Programme */
        }
        return d == NULL;   /* nicht lesbar zählt als wichtig, wie überall (Prüfung 826 P2-1); gelesen und keine Kennung darin: bleibt wie bisher */
    }
    return false;
}
/* Prüfung 823 P2-3: eigene Dateien auf M.2 und erweitertem Speicher hießen "neu herunterladen", auf dem USB-Laufwerk seit 1.5 "Inhalt unklar". Nur der Text - Farbe und
 * Auswahl bleiben. Mit Kennung im Pfad oder als Programmdatei ist es Homebrew, das man neu laden kann */
static bool eigen_unklar(const eintrag *f)
{
    if (f->Art != ART_DATEI || (f->Ort != ORT_M2 && f->Ort != ORT_ERW) || f->ToolKachel || f->Begleit || f->HochName || f->RepoName || f->KachelId || f->SammelName || f->RestVon || f->ToolOrdner || f->PfadeBasis.n == 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (h_m(f->PfadeBasis.e[j], "(?-i)[A-Z]{4}\\d{5}") || h_m(f->PfadeBasis.e[j], "\\.(elf|bin)$")) return false;
    return true;
}
static void wichtig_gefunden(eintrag *f, const char *fund)
{
    f->Art = ART_TOOL_DATEN_WICHTIG; f->WichtigLeer = false;
    f->WichtigWas = T("vermutlich eigene Spiele, Spielstände oder Sicherungen", "probably own games, saves or backups");
    f->WichtigFund = fund;
}
/* dasselbe für Ordner unter homebrew, auf M.2 und USB und für die Daten-Ordner einzelner Apps (/data/<Ordner>/<Kennung>): sie hießen "neu herunterladen" */
static void wichtig_ordner(kern *k, eintrag *f)
{
    if ((f->Art != ART_DATEI && f->Art != ART_UNBEKANNT) || f->Kachel || f->Gesperrt || f->SmDatei || f->PkgArt || f->PkgOffen || f->PlSpiel || f->PlSpst || f->KrakenId || (f->Quelle && f->Quelle[0])) return;
    if (f->Art == ART_UNBEKANNT) {   /* ein Ordner in /data ohne Programm (Emulator schon gelöscht, seine Spielstände noch da) hieß "Rest" bzw. "Inhalt unklar"; auf USB bleibt "Inhalt unklar" */
        const char *p = f->PfadeBasis.n > 0 ? f->PfadeBasis.e[0] : "";
        if (f->PfadeBasis.n != 1) return;
        if (h_m(p, "^/user/data/.+/(saves?|save_?data|save_?games?|save_?states?|memcards?|memory ?cards?)/") && h_m(p, TIEF_DATEI_RX) && !wirklich_ordner(k, p)) { wichtig_gefunden(f, h_blatt(k->a, p)); f->WichtigEigen = true; return; }   /* F-141, wie unten */
        if (!h_m(p, "^/user/data/[^/]+$") || !wirklich_ordner(k, p)) return;
        const char *fund = eigener_stand(k, f, p, true); if (!fund && spiel_im_ordner(k, p)) fund = "sce_sys"; if (fund) wichtig_gefunden(f, fund); f->WichtigEigen = fund != NULL;
        return;
    }
    for (int j = 0; j < f->PfadeBasis.n && j < 200; j++) {   /* Prüfung 823 P3-3: war 8 */
        const char *p = f->PfadeBasis.e[j];
        /* NEU 2.1 (F-141): liegt in einem Ordner sonst nichts, steht die Speicherkarte oder Spielstand-Datei für sich ("PCSX2.bak – memcards/Mcd001.ps2") */
        if (h_m(p, TIEF_DATEI_RX) && h_m(p, "/(saves?|save_?data|save_?games?|save_?states?|memcards?|memory ?cards?)/") && !wirklich_ordner(k, p)) { wichtig_gefunden(f, h_blatt(k->a, p)); f->WichtigPfad = p; f->WichtigEigen = true; return; }
        if (!h_m(p, "^(/user/data/homebrew/[^/]+(/[^/]+)?|/mnt/(ext|usb)\\d+/[^/]+(/[^/]+){0,2}|/user/data/[^/]+/(?-i)[A-Z]{4}\\d{5})$") || !wirklich_ordner(k, p)) continue;
        const char *n = h_blatt(k->a, p), *fund = NULL;
        if (h_m(n, WICHTIG_ORDNER_RX)) { int r = TIEF_INHALT; if (!ohne_inhalt(k, p, 1, &r)) fund = n; }
        else fund = eigener_stand(k, f, p, true);
        if (!fund && spiel_im_ordner(k, p)) fund = "sce_sys";
        if (fund) { wichtig_gefunden(f, fund); f->WichtigPfad = p; f->WichtigEigen = true; return; }
    }
}
static void wichtiger_inhalt(kern *k, eintrag *f)
{
    if (f->Art != ART_TOOL_DATEN || f->PfadeBasis.n == 0) return;
    arena *a = k->a;
    if (f->RestWichtig) {   /* NEU 1.9 (Prüfung 678 P3-5): im Rest eines zerlegten Datenordners blieb, was zu zwei Dingen passt - rot */
        f->Art = ART_TOOL_DATEN_WICHTIG;
        f->WichtigWas = T("vermutlich eigene Spiele, Spielstände oder Sicherungen", "probably own games, saves or backups");
        f->WichtigFund = NULL; return;
    }
    /* NEU 1.6 (Prüfung 631): Rest eines aufgeklappten Programmordners (RestVon) - geprüft wird der Rest selbst: ein nicht leerer Ordner
     * roms/saves/... oder eine Spielstand-Datei ist wichtig wie im ganzen Ordner (sonst stünde z. B. itemzflow/saves gelb da) */
    if (f->RestVon && f->PfadeBasis.n == 1) {
        const char *q = f->PfadeBasis.e[0], *n = h_blatt(a, q);
        bool w = h_m(n, "\\.(ps2|mcd|mcr|srm|sav)$");
        if (!w && h_m(n, WICHTIG_ORDNER_RX)) {
            dliste *innen = NULL;
            VERSUCHE { innen = s_liste(k->S, q, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); innen = NULL; } ENDE_VERSUCHE;
            w = innen && innen->n > 0;
        }
        if (!w && !h_m(n, TIEF_AUS_RX) && wirklich_ordner(k, q)) { const char *t = eigener_stand(k, f, q, false); if (t) { wichtig_gefunden(f, VERB(a, n, "/", t)); return; } }   /* NEU 2.1 (F-138) */
        if (w) {
            f->Art = ART_TOOL_DATEN_WICHTIG;
            f->WichtigWas = T("vermutlich eigene Spiele, Spielstände oder Sicherungen", "probably own games, saves or backups");
            f->WichtigFund = n;
        }
        return;
    }
    const char *p = f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0];
    if (!h_m(p, "^/user/data/(homebrew/)?[^/]+$")) return;
    /* Codex-Prüfung 56: eine einzelne Speicherkarten-/Spielstand-Datei (z. B. /user/data/Emulator.sav) ist selbst der Spielstand */
    if (!f->ToolOrdner && f->PfadeBasis.n == 1 && h_m(p, "\\.(ps2|mcd|mcr|srm|sav)$")) {
        f->Art = ART_TOOL_DATEN_WICHTIG;
        f->WichtigWas = T("vermutlich eigene Spiele, Spielstände oder Sicherungen", "probably own games, saves or backups");
        f->WichtigFund = h_blatt(a, p);
        return;
    }
    dliste *dl = NULL;
    VERSUCHE { dl = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    sliste fund = {0};
    for (int i = 0; dl && i < dl->n && fund.n < 4; i++) {
        const char *n = dl->e[i].name;
        if (dl->e[i].ist_link) continue;
        if (dl->e[i].ist_ordner && h_m(n, WICHTIG_ORDNER_RX)) {
            /* Prüfung 677 (P3): nach dem Zerlegen (datenordner_aufteilen) gehört der Sammelordner nicht mehr zu diesem Eintrag - kein Hinweis */
            const char *sq = VERB(a, p, "/", n); bool gehoert = false;
            for (int j = 0; j < f->PfadeBasis.n && !gehoert; j++) { const char *b = f->PfadeBasis.e[j]; size_t bl = strlen(b); gehoert = !strcmp(b, sq) || (!strncmp(sq, b, bl) && sq[bl] == '/') || (!strncmp(b, sq, strlen(sq)) && b[strlen(sq)] == '/'); }
            if (!gehoert) continue;
            dliste *innen = NULL;
            VERSUCHE { innen = s_liste(k->S, VERB(a, p, "/", n), false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); innen = NULL; } ENDE_VERSUCHE;
            if (innen && innen->n > 0) sl_add(a, &fund, n);
        } else if (!dl->e[i].ist_ordner && h_m(n, "\\.(ps2|mcd|mcr|srm|sav)$") && S_GR(k->S, VERB(a, p, "/", n), &dl->e[i]) != 0) sl_add(a, &fund, n);   /* nicht feststellbar zählt als wichtig */
    }
    if (fund.n == 0) {   /* NEU 2.1 (F-138): auch tiefer im Ordner */
        const char *t = dl ? eigener_stand(k, f, p, false) : NULL;
        if (t) wichtig_gefunden(f, t);
        return;
    }
    f->Art = ART_TOOL_DATEN_WICHTIG;
    f->WichtigWas = T("vermutlich eigene Spiele, Spielstände oder Sicherungen", "probably own games, saves or backups");
    f->WichtigFund = sl_join(a, &fund, ", ");
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 2): /data/etaHEN stand mit 0 Byte rot da ("deine eigenen Cheats, Plugins und Spiel-Dumps
 * endgültig weg"), obwohl nichts darin liegt. Ein Ordner, der als wichtig gilt, in dem aber nachweislich keine Datei mit Inhalt liegt,
 * ist nur ein Einstellungs-Ordner (gelb, "startet mit Grundeinstellungen"). Nur lesen, höchstens 3 Ebenen tief und 200 Einträge; nicht
 * lesbar, eine Verknüpfung, eine unbekannte Größe oder die Grenze erreicht = bleibt rot. */
#define LEER_TIEFE 3
#define LEER_MAX 200
static bool ohne_inhalt(kern *k, const char *p, int tiefe, int *rest)
{
    if (tiefe > LEER_TIEFE) return false;
    dliste *volatile dl = NULL;
    VERSUCHE { dl = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    if (!dl) return false;
    for (int i = 0; i < dl->n; i++) {
        if (--*rest < 0 || dl->e[i].ist_link) return false;
        if (!dl->e[i].ist_ordner) { if (S_GR(k->S, VERB(k->a, p, "/", dl->e[i].name), &dl->e[i]) != 0) return false; continue; }
        if (!ohne_inhalt(k, VERB(k->a, p, "/", dl->e[i].name), tiefe + 1, rest)) return false;
    }
    return true;
}
static void wichtig_leer(kern *k, eintrag *f)
{
    if (f->Art != ART_TOOL_DATEN_WICHTIG || f->ToolOrdner || f->PfadeBasis.n == 0) return;
    int rest = LEER_MAX;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!ohne_inhalt(k, f->PfadeBasis.e[j], 1, &rest)) return;
    f->Art = ART_TOOL_DATEN; f->WichtigLeer = true;
}
/* NEU 1.3 (Wächter 18.11.2026; PS5Upload v12.6.5 legt Spielstand-Sicherungen zusätzlich auf M.2 und USB ab: <Speicher>/ps5upload/save-backups):
 * ein Ordner auf einem Speicher (/mnt/extN, /mnt/usbN, auch .../homebrew/<Ordner>), der einem Tool gehört, in dessen Ordner nachweislich
 * Unersetzliches liegt (wichtig_was - dieselbe Liste wie für /data/<Ordner>), ist rot wie dort - bis 1.2 stand er gelb mit "neu herunterladen".
 * Nur, was sonst als gewöhnliche Datei/unbekannter Inhalt gälte; Spiele, Kacheln, PKG-Dateien, Playden und Gesperrtes bleiben, wie sie sind.
 * Ist darin nachweislich nichts mit Inhalt, bleibt es gelb (wichtig_leer). */
static void wichtig_laufwerk(eintrag *f)
{
    if ((f->Art != ART_DATEI && f->Art != ART_UNBEKANNT) || f->Kachel || (f->Gesperrt && !(f->PfadeBasis.n > 0 && kern_sicherung_pfad(f->PfadeBasis.e[0]))) || f->SmDatei || f->PkgArt || f->PkgOffen || f->PlSpiel || f->PlSpst
        || f->KrakenId || (f->Quelle && f->Quelle[0]) || f->PfadeBasis.n == 0) return;
    arena *a = arena_neu();
    const char *w = NULL, *dn = NULL;
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        htreffer m = h_mt(a, f->PfadeBasis.e[j], "^/mnt/(?:ext|usb)\\d+/(?:homebrew/)?([^/]+)(?:/|$)");
        if (!m.ok || !strcmp(m.gr[1], "homebrew") || (dn && strcmp(dn, m.gr[1]) != 0)) { w = NULL; dn = NULL; break; }
        dn = m.gr[1];
        w = wichtig_was(dn);
        if (!w) break;
    }
    if (w && dn) { f->Art = ART_TOOL_DATEN_WICHTIG; f->WichtigWas = w; if (!strncasecmp(dn, "PS5-Cleanup-Sicherung", 21) && dn[21]) f->WichtigEigen = true; }
    arena_frei(a);
}
/* NEU 1.3 (da_Chris86 21.11.2026 14:51, WK Store legt /data/autojb-store-only-backup mit app.db und appinfo.db an): ein Ordner direkt unter
 * /user/data, der keinem Programm zugeordnet ist und eine Kopie von Sonys App-Datenbank enthaelt (app.db oder appinfo.db, echte SQLite-Datei),
 * ist eine Sicherung - nie automatisch gewaehlt, nur einzeln (kern_db_sicherung erkennt sie am Text). Gilt fuer jedes Programm. */
static void db_kopie_im_ordner(kern *k, eintrag *f)
{
    /* Codex-Prüfung 527 (1): steht der Ordner nur zur Anzeige im Block einer Programmdatei ohne Kachel (Begleit, payload_dateien), bleibt die
     * Prüfung - sonst fehlte die Sicherungs-Markierung und Block-Haken/vollständige Bereinigung nähmen die Kopie mit */
    bool begleit_kachel = f->Begleit && (f->Begleit->KachelId || f->Begleit->Kachel);
    if ((f->Kat != 5 && f->Kat != 6) || f->ToolKachel || begleit_kachel || f->Kachel || f->KachelId || f->Teil || f->Jailbreak || f->Gesperrt || f->PfadeBasis.n < 1 || kern_db_sicherung(f)) return;
    arena *a = arena_neu();
    /* Codex-Prüfung 528 (1): auch der REST eines Ordners, aus dem vorher etwas herausgelöst wurde (z. B. eine PKG-Datei, merke_pkg_ordner) -
     * dann stehen statt des Ordners seine übrigen Dateien im Eintrag. Alle Pfade müssen im selben Ordner direkt unter /user/data liegen; geprüft
     * wird eine app.db/appinfo.db, die der Eintrag selbst löschen würde (der Ordner selbst oder genau diese Datei). */
    const char *ord = NULL; bool ganz = false, ok = true;
    for (int j = 0; j < f->PfadeBasis.n && ok; j++) {
        htreffer m = h_mt(a, f->PfadeBasis.e[j], "^/user/data/([^/]+)(/|$)");
        if (!m.ok || (ord && strcmp(ord, m.gr[1]))) { ok = false; break; }
        ord = m.gr[1];
        if (!strcmp(f->PfadeBasis.e[j], VERB(a, "/user/data/", ord))) ganz = true;
    }
    bool ja = false;
    static const char *const N[] = { "app.db", "appinfo.db" };
    for (int i = 0; ok && ord && i < 2 && !ja; i++) {
        const char *db = VERB(a, "/user/data/", ord, "/", N[i]);
        bool dabei = ganz;
        for (int j = 0; j < f->PfadeBasis.n && !dabei; j++) if (!strcmp(f->PfadeBasis.e[j], db)) dabei = true;
        const unsigned char *d = NULL; size_t n = 0;
        ja = dabei && s_kopf(k->S, db, 16, &d, &n) && d && n >= 15 && !memcmp(d, "SQLite format 3", 15);
    }
    if (ja) f->Text = f->TextBasis = VERB(k->a, T("Sicherung von Sonys App-Datenbank im Ordner ", "Backup of Sony's app database in folder "), ord);
    arena_frei(a);
}
/* NEU 1.3 (da_Chris86 21.11.2026 14:51): "Inhalt unklar" - ein Ordner, dessen Besitzer PS5 Cleanup nicht kennt. Bleibt einzeln waehlbar,
 * die vollstaendige Bereinigung laesst ihn liegen (kern_auswahl.c komplett_basis) und sagt das (ablauf.c). Ein Rest, den nachweislich kein
 * Programm nennt (rest_ungenannt), gehoert nicht dazu.
 * Daten in Sonys App-Ordnern ohne installierte App (ART_APP_DATEN, "echte Waise") sind Reste und bleiben in der vollstaendigen Bereinigung. */
/* NEU 1.3: die beiden Ordner von WK Store (wkstore_teil) als ein Block unter "Jailbreak" - Kopf ist wkal (sonst die Sicherung), die Sicherung
 * steht darunter (nur Anzeige: jede Zeile behält ihren Haken). Die Sicherung ist eine Kopie von Sonys App-Datenbank (geprüft am Dateikopf). */
static int wkstore_teil(const eintrag *f);
static int wkprog_pfad(const eintrag *f);
static void wkstore_block(kern *k)
{
    eintrag *w = NULL, *s = NULL; int si = -1, wi = -1;
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i]; int t = wkstore_teil(f);
        if (f->Gesperrt || f->ToolKachel || f->Begleit || f->KachelId) continue;
        if (t == 1 && !w) { w = f; wi = i; } else if (t == 2 && !s) { s = f; si = i; }
    }
    if (!w && !s) return;
    if (s) {
        arena *a = arena_neu(); bool ja = false;
        static const char *const N[] = { "app.db", "appinfo.db" };
        for (int i = 0; i < 2 && !ja; i++) {
            const unsigned char *d = NULL; size_t n = 0;
            ja = s_kopf(k->S, VERB(a, s->PfadeBasis.e[0], "/", N[i]), 16, &d, &n) && d && n >= 15 && !memcmp(d, "SQLite format 3", 15);
        }
        arena_frei(a);
        if (ja) s->Text = s->TextBasis = VERB(k->a, T("Sicherung von Sonys App-Datenbank im Ordner autojb-store-only-backup", "Backup of Sony's app database in folder autojb-store-only-backup"), kern_nur_einzeln_text());
    }
    eintrag *kopf = w ? w : s;
    kopf->OhneKachel = true; kopf->BlockName = s ? "WK Store" : "WebKit-Autoloader";
    if (w && s) {
        s->Begleit = w;
        s->Text = VERB(k->a, "   – ", s->Text); s->TextBasis = VERB(k->a, "   – ", s->TextBasis);
        if (si != wi + 1) {   /* die Sicherung direkt hinter den Kopf */
            if (si < wi) { memmove(&k->Funde.e[si], &k->Funde.e[si + 1], sizeof(k->Funde.e[0]) * (size_t)(wi - si)); k->Funde.e[wi] = s; }
            else { memmove(&k->Funde.e[wi + 2], &k->Funde.e[wi + 1], sizeof(k->Funde.e[0]) * (size_t)(si - wi - 1)); k->Funde.e[wi + 1] = s; }
        }
    }
    /* NEU 1.3 (da_Chris86 21.11.2026 19:08-19:11: "Elf Launcher gehört nicht zur Kategorie Jailbreak ... dann musst du schon eine Warnung tun"):
     * WK Store legt den Elf Launcher an (Kachel ELFL00001, Ordner /data/elf-launcher - Quellcode src/app_installer.c wkali_install_companions)
     * und öffnet ihn nach dem Jailbreak. Laut Quellcode (frontend/autoloader/js/launcher.js elboot.sendInstalled) läuft der Jailbreak auch ohne
     * ihn - WK Store startet dann seine mitgebrachte Kopie; weg sind die Kachel und die Einstellungen. Der Elf Launcher bleibt, wo Sony ihn
     * führt (unter Spiele); beide Seiten bekommen einen Satz zum Zusammenhang. Nur Anzeige - Auswahl und Löschen ändern sich nicht. */
    {
        bool el = false;
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            const eintrag *h = f->ToolKachel ? f->ToolKachel : f;
            bool ja = (h->KachelId && !strcmp(h->KachelId, "ELFL00001"))
                   || (f->PfadeBasis.n >= 1 && (r_m(f->PfadeBasis.e[0], "^/user/data/elf-launcher(/|$)") || r_m(f->PfadeBasis.e[0], "/app/ELFL00001(/|$)")));
            if (!ja || f->Gesperrt) continue;
            f->Bezug = T("Gehört zu WK Store: WK Store hat den Elf Launcher angelegt und öffnet ihn nach dem Jailbreak. Der Jailbreak läuft auch ohne ihn weiter – WK Store startet dann seine mitgebrachte Kopie. Gelöscht sind aber die Kachel und deine Einstellungen im Elf Launcher weg.",
                         "Belongs to WK Store: WK Store created the Elf Launcher and opens it after the jailbreak. The jailbreak keeps working without it – WK Store then starts its own bundled copy. But once deleted, the tile and your settings in the Elf Launcher are gone.");
            f->BezugWarnung = T("Hinweis: Gehört zu WK Store – der Jailbreak läuft weiter, aber Kachel und Einstellungen des Elf Launchers sind danach weg.",
                                "Note: belongs to WK Store – the jailbreak keeps working, but the Elf Launcher's tile and settings are gone afterwards.");
            el = true;
        }
        for (int i = 0; el && i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            if (f == kopf || f == w || f == s)
                f->Bezug = T("Den Elf Launcher (unter Spiele) hat WK Store mit angelegt – er läuft nur nach einem Jailbreak.",
                             "WK Store also created the Elf Launcher (under Games) – it only runs after a jailbreak.");
        }
    }
    /* NEU 1.3 (da_Chris86 21.11.2026 18:28): die selbst hochgeladenen Programme, die WK Store einrichten bzw. wieder entfernen (JB_WKSTORE_PROG),
     * stehen im Block des Einstiegs statt unter Apps - nur einzeln wählbar wie die anderen Teile, jede Zeile behält ihren Haken. Der Block zeigt
     * das Bild des Einrichtungsprogramms. */
    pliste prog = {0};
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i]; int wp = wkprog_pfad(f);
        /* Codex-Prüfung 528 (2): Begleit nur zur Anzeige (z. B. an das gleichnamige Original auf dem USB-Stick, repo_kopien_ordnen) hält das
         * Programm nicht mehr aus dem Block des Einstiegs - sonst bliebe es ohne Jailbreak-Merkmal und "Alles bereinigen" nähme es mit */
        if (!wp || f == kopf || f->Gesperrt || f->ToolKachel || f->KachelId || f->Jailbreak || (f->Begleit && f->Begleit->Jailbreak)) continue;
        f->Jailbreak = true; f->NurEinzeln = true;
        if (f->Kat != 7) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = 7; }
        f->Begleit = kopf;
        f->Text = VERB(k->a, "   – ", f->Text, kern_nur_einzeln_text()); f->TextBasis = VERB(k->a, "   – ", f->TextBasis, kern_nur_einzeln_text());
        if (wp == 3 && !kopf->BildDatei && f->BildDatei) kopf->BildDatei = f->BildDatei;
        if (kopf->Bezug) f->Bezug = kopf->Bezug;
        pl_add(k->a, &prog, f);
    }
    if (prog.n > 0) {
        eintrag *nach = (w && s) ? s : kopf;
        pliste neu = {0};
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i]; bool p = false;
            for (int j = 0; j < prog.n && !p; j++) if (prog.e[j] == f) p = true;
            if (p) continue;
            pl_add(k->a, &neu, f);
            if (f == nach) for (int j = 0; j < prog.n; j++) pl_add(k->a, &neu, prog.e[j]);
        }
        k->Funde = neu;
    }
}
void kern_arten_setzen(kern *k)
{
    tief_gelesen = 0;
    wkstore_block(k);
    FUER_ALLE(f) {
        db_kopie_im_ordner(k, f);
        f->Art = art_von(k, f);
        if (f->Art == ART_TOOL_DATEN_WICHTIG && (f->PlSpst || playden_spielstand(ohne_ort(f))))   /* NEU 1.0.10 */
            f->WichtigWas = T("die Spielstände und Einstellungen dieses Spiels", "this game's saves and settings");
        wichtiger_inhalt(k, f);
        wichtig_ordner(k, f);   /* NEU 2.1 (F-138) */
        wichtig_laufwerk(f);  /* NEU 1.3: Sicherungen eines Tools auf M.2/USB (PS5Upload save-backups) */
        wichtig_leer(k, f);   /* NEU 1.0.8 (Befund 2) */
        if (playden_daten(f)) f->Art = ART_TOOL_DATEN_WICHTIG;   /* NEU 1.0.10 (19:51) */
        f->Rot = kern_ampel(f) == AMPEL_ROT || f->AufnRest;
    }
    if (tief_gelesen > TIEF_GESAMT) kern_melde(k, a_fmt(k->a, TP("Suche nach Spielständen: Grenze von %d Ordnern erreicht, weitere Ordner nur oberflächlich geprüft", "Search for saves: limit of %d folders reached, further folders checked only on the surface"), TIEF_GESAMT));   /* Prüfung 825 P2-2 */
}

/* kurzer Satz neben der Zeile (Textliste "So steht es in der Zeile", Spalte "Daneben") */
/* Prüfung 779: "nichts geht verloren" war für Sonys Notizen zum Cloud-Abgleich nicht belegt - sicher ist nur, dass kein Spielstand darin liegt */
static const char *cloud_notiz(const eintrag *f)
{
    const char *t = f->TextBasis ? f->TextBasis : "";
    return beg(t, "Notiz zum Cloud-Abgleich", "Cloud sync note") || beg(t, "Notizen zum Cloud-Abgleich ohne Spielstand (", "Cloud sync notes without saved data (")
         ? T("nur eine Notiz der PS5, kein Spielstand", "just a note of the PS5, not a save") : NULL;
}
/* NEU 1.9 (21.12.2026): die Merkliste fürs Programmlesen auf dem USB-Laufwerk */
static bool merkliste_datei(const eintrag *f)
{
    if (f->Art != ART_PROTOKOLL || f->PfadeBasis.n <= 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!strstr(f->PfadeBasis.e[j], "/ps5cleanup_merkliste.")) return false;
    return true;
}
const char *kern_folge(const eintrag *f)
{
    if (cloud_notiz(f)) return cloud_notiz(f);
    if (f->AufnRest) return T("nichts geht verloren", "nothing is lost");   /* NEU 2.0 (B5/B10): Reste ohne Aufnahme */
    if (merkliste_datei(f)) return T("Merkliste von PS5 Cleanup – wird beim nächsten Nachschauen neu angelegt", "PS5 Cleanup's note list – recreated on the next scan");
    if (f->SonyKachel) return T("Kachel ist danach weg", "tile is gone afterwards");   /* E-2712-24 */
    if (f->Achtung) return T("Ohne PSN fehlen danach womöglich Kachelbilder.", "Without PSN, tile images may be missing afterwards.");   /* NEU 1.9 (GitHub #9) */
    if (f->PkgOffen) return T("kann PKG-Dateien enthalten – endgültig weg", "may contain PKG files – gone for good");   /* Codex-Prüfung 90 */
    if (f->KrakenId) return T("dein Spiel – endgültig weg", "your game – gone for good");   /* NEU 1.3: Kraken Mount */
    if (playden_starter(f)) return T("über Playden neu installieren", "reinstall via Playden");
    if (playden_daten(f)) return T("Playden startet danach nicht mehr", "Playden no longer starts afterwards");   /* NEU 1.0.10 (19:51) */
    if (f->PlSpst) return T("endgültig weg, außer Steam Cloud hat sie", "gone for good unless Steam Cloud has them");   /* NEU 1.0.10 */
    if (f->MitApp == 2 && f->ToolKachel) return (APP_TEIL(f) ? T("geht nur mit der App", "goes only with the app") : T("geht nur mit dem Spiel", "goes only with the game"));   /* NEU 1.3: ps4mount-Daten eines installierten Spiels */
    if (autoload_liste(f)) return T("Jailbreak läuft weiter, nur die Startliste ist weg", "jailbreak keeps working, only the start list is gone");   /* NEU 1.8 */
    if (wkstore_teil(f) == 1) return T("WK Store nutzt den Ordner weiter", "WK Store keeps using the folder");   /* NEU 1.3 */
    if (wkstore_teil(f) == 2) return T("endgültig weg", "gone for good");
    if (wkstore_teil(f) >= 3) return T("neu hochladen", "upload again");
    if (sm_zusatz(f)) return T("Update und Zusatzinhalte endgültig weg", "update and add-ons gone for good");   /* NEU 1.5 (Muxi) */
    if (f->Art == ART_TR_ZAEHLER && f->Ps4TrSpiele > 0) return T("geht nur mit deinen PS4-Trophäen – endgültig weg", "goes only with your PS4 trophies – gone for good");   /* NEU 1.9 */
    switch (f->Art) {
    case ART_SPIEL:              return T("neu installieren nötig", "reinstall needed");
    case ART_APP:                return T("neu installieren und neu anmelden", "reinstall and sign in again");   /* 2.0: nicht "neu laden" (Store) */
    case ART_UPDATE:
    case ART_DLC:                return (APP_TEIL(f) ? T("geht nur mit der App", "goes only with the app") : T("geht nur mit dem Spiel", "goes only with the game"));
    case ART_SM_KACHEL:          return T("kommt von selbst wieder", "comes back by itself");
    case ART_SM_DATEI:           return T("endgültig weg", "gone for good");
    case ART_SM_TOT:             return T("es geht nichts verloren", "nothing is lost");
    case ART_ABBILD:             return T("dein Spiel – endgültig weg", "your game – gone for good");
    case ART_SPIELSTAND:         return T("endgültig weg, außer du hast eine Sicherung", "gone for good unless you have a backup");
    case ART_TR_FORTSCHRITT:     return T("endgültig weg", "gone for good");
    case ART_TR_ZAEHLER:         return T("Anzeige kann sich ändern", "display may change");
    case ART_TR_LISTE:           return T("kommt beim Spielstart wieder", "comes back when the game starts");
    case ART_TR_LISTE_REST:      return T("es geht nichts verloren", "nothing is lost");
    case ART_TR_DATEN:           return T("Inhalt unklar – lieber stehen lassen", "content unclear – better keep it");
    case ART_AUFNAHMEN:          return T("endgültig weg", "gone for good");
    case ART_AUFNAHME_UNFERTIG:  return T("ließ sich nicht abspielen", "could not be played anyway");
    case ART_GALERIE_REST:       return T("es geht nichts verloren", "nothing is lost");
    case ART_GALERIE_SONST:      return T("Inhalt unklar – lieber stehen lassen", "content unclear – better keep it");
    case ART_TOOL_KACHEL:        return T("Tool neu installieren", "reinstall the tool");
    case ART_TOOL_DATEN:         return T("startet mit Grundeinstellungen", "starts with default settings");
    case ART_TOOL_DATEN_WICHTIG: return f->WichtigFund ? T("deine Daten – endgültig weg", "your data – gone for good") : T("eigene Sicherungen endgültig weg", "own backups gone for good");
    case ART_DATEI:              if (eigen_unklar(f)) return T("Inhalt unbekannt", "content unknown");
                                 return kern_selbst_hochgeladen(f) ? T("selbst hochgeladen – neu hochladen", "uploaded by you – upload again") : T("neu herunterladen", "download again");
    case ART_PAKET_DATEI:        return T("endgültig weg", "gone for good");
    case ART_REST:               return T("es geht nichts verloren", "nothing is lost");
    case ART_FAKE_LIZENZ:        return T("kommt mit dem Spiel wieder", "comes back with the game");
    case ART_APP_DATEN:          return T("Inhalt unbekannt", "content unknown");
    case ART_UNBEKANNT:          /* NEU 1.0.10 (da_Chris86 11.11.2026): nachdem die Programme selbst gelesen wurden - kein Programm nennt den Ordner */
        return rest_ungenannt(f) ? T("von keinem Programm genannt", "named by no program") : T("Inhalt unbekannt", "content unknown");
    case ART_SPIEL_SICHERUNG:    return f->PlImport ? T("deine Daten – endgültig weg", "your data – gone for good") : T("deine Original-Spiele – endgültig weg", "your original games – gone for good");
    case ART_JAILBREAK:          return T("Jailbreak danach neu einrichten", "set up the jailbreak again afterwards");
    case ART_ALTE_SICHERUNG:     return T("wird nicht mehr gebraucht", "no longer needed");
    case ART_USB_KOPIE:          return T("deine Daten – endgültig weg", "your data – gone for good");   /* NEU 1.0.8 */
    case ART_PROTOKOLL:          return T("Protokoll – nur zum Nachlesen", "log – for reference only");   /* NEU 1.0.8 */
    case ART_STORE_FASSUNG:      return T("ältere Fassung samt deinen Dateien – endgültig weg", "older version with your files – gone for good");   /* NEU 1.0.9 (#145) */
    default:                     return T("neu einrichten oder neu laden", "set up or download again");
    }
}

/* NEU 1.0.8 (Arbeitsplan 4.3, K5): kurze Fassung für das Schildchen in der Zeile der neuen Auswahl - der ganze Satz steht rechts im
 * Kasten ("Was passiert danach?", kern_art_info). Bis 1.0.7 brach z. B. "endgültig weg, außer du hast eine Sicherung" in jeder Zeile um. */
const char *kern_folge_kurz(const eintrag *f)
{
    if (cloud_notiz(f)) return cloud_notiz(f);
    if (f->AufnRest) return T("nichts geht verloren", "nothing is lost");   /* NEU 2.0 (B5/B10) */
    if (merkliste_datei(f)) return T("wird neu angelegt", "gets recreated");
    if (f->SonyKachel) return T("Kachel ist danach weg", "tile is gone afterwards");   /* E-2712-24 */
    if (f->Achtung) return T("Kachelbilder fehlen womöglich", "tile images may be missing");   /* NEU 1.9 (GitHub #9) */
    if (f->KrakenId) return T("endgültig weg", "gone for good");   /* NEU 1.3: Kraken Mount */
    if (f->PkgOffen) return T("endgültig weg", "gone for good");   /* Prüfung 823 P2-1: wie kern_folge und kern_ampel */
    if (playden_starter(f)) return T("neu installieren", "reinstall");
    if (playden_daten(f)) return T("Playden startet nicht mehr", "Playden won't start");   /* NEU 1.0.10 (19:51) */
    if (f->MitApp == 2 && f->ToolKachel) return (APP_TEIL(f) ? T("nur mit der App", "only with the app") : T("nur mit dem Spiel", "only with the game"));   /* NEU 1.3 */
    if (autoload_liste(f)) return T("Startliste weg", "start list gone");   /* NEU 1.8 */
    if (wkstore_teil(f) == 1) return T("nur einzeln", "individually only");   /* NEU 1.3: Ordner von WK Store - kein "neu einrichten" (der Start steckt in der PS-Store-Kachel) */
    if (wkstore_teil(f) == 2) return T("endgültig weg", "gone for good");
    if (wkstore_teil(f) >= 3) return T("neu hochladen", "upload again");
    if (sm_zusatz(f)) return T("Zusatzinhalte weg", "add-ons gone");   /* NEU 1.5 (Muxi) */
    if (f->Art == ART_TR_ZAEHLER && f->Ps4TrSpiele > 0) return T("endgültig weg", "gone for good");   /* NEU 1.9 */
    switch (f->Art) {
    case ART_SPIEL: case ART_TOOL_KACHEL:            return T("neu installieren", "reinstall");
    case ART_APP:                                    return T("neu installieren", "reinstall");   /* 2.0: nicht "neu laden" (Store) */
    case ART_UPDATE: case ART_DLC:                   return (APP_TEIL(f) ? T("nur mit der App", "only with the app") : T("nur mit dem Spiel", "only with the game"));
    case ART_SM_KACHEL:                              return T("kommt wieder", "comes back");
    /* 1.0.9 (PS5-Test 09.11.2026 20:14, da_Chris86 "Sicher, dass das die Fehler sind"): Schild und Farbe passen zusammen - beide sind gelb
     * ("kommt" nicht sicher von selbst wieder: Trophäen-Liste bei selbst kopierten Spielen, Fake-Lizenz nur mit dem Spiel), also auch der
     * gelbe Text wie in der Farb-Erklärung ("Lässt sich zurückholen") */
    case ART_TR_LISTE:                               return T("neu laden", "download again");
    case ART_FAKE_LIZENZ:                            return T("neu installieren", "reinstall");
    case ART_SM_TOT: case ART_TR_LISTE_REST: case ART_GALERIE_REST: case ART_REST: return T("nichts geht verloren", "nothing is lost");
    case ART_SM_DATEI: case ART_ABBILD: case ART_SPIELSTAND: case ART_TR_FORTSCHRITT: case ART_AUFNAHMEN: case ART_TOOL_DATEN_WICHTIG:
    case ART_SPIEL_SICHERUNG:                        return T("endgültig weg", "gone for good");
    case ART_TR_ZAEHLER:                             return T("Anzeige ändert sich", "display changes");
    case ART_TR_DATEN: case ART_GALERIE_SONST: case ART_APP_DATEN: return T("Inhalt unklar", "content unclear");
    case ART_UNBEKANNT:                              return rest_ungenannt(f) ? T("Rest", "leftover") : T("Inhalt unklar", "content unclear");   /* NEU 1.0.10 */
    case ART_AUFNAHME_UNFERTIG:                      return T("war unbrauchbar", "was unusable");
    case ART_TOOL_DATEN:                             return T("neu einrichten", "set up again");
    case ART_DATEI:                                  if (eigen_unklar(f)) return T("Inhalt unklar", "content unclear");   /* Prüfung 823 P2-3 */
                                                     return kern_selbst_hochgeladen(f) ? T("neu hochladen", "upload again") : T("neu herunterladen", "download again");
    case ART_PAKET_DATEI:                            return T("endgültig weg", "gone for good");   /* NEU 1.0.8 (Befund 12) */
    case ART_JAILBREAK:                              return T("Jailbreak neu einrichten", "set up jailbreak again");
    case ART_ALTE_SICHERUNG:                         return T("nicht mehr gebraucht", "no longer needed");
    case ART_USB_KOPIE:                              return T("endgültig weg", "gone for good");   /* NEU 1.0.8 */
    case ART_PROTOKOLL:                              return T("nur zum Nachlesen", "for reference only");   /* NEU 1.0.8 */
    case ART_STORE_FASSUNG:                          return T("endgültig weg", "gone for good");   /* NEU 1.0.9 (#145) */
    default:                                         return T("neu einrichten", "set up again");
    }
}
/* Name aus "Name (PPSA12345) - Art" bzw. "Vorsatz: Name ..." - ohne Kennung, ohne Marken "  [...]" */
static const char *name_von(arena *a, const char *t, const char *vorsatz)
{
    if (vorsatz && txt_beginnt(t, vorsatz)) t += strlen(vorsatz);
    const char *m = strstr(t, "  [");
    if (m) t = a_kopie_n(a, t, (size_t)(m - t));
    int p = txt_index(t, ") - ");
    if (p >= 0) t = a_kopie_n(a, t, (size_t)p + 1);
    htreffer mn = h_mt(a, t, "^[A-Z]{4}\\d{5} \\((.+)\\)$");   /* "PPSA01326 (ASTRO PLAYROOM)" -> "ASTRO PLAYROOM" */
    if (mn.ok && strcmp(mn.gr[1], T("Spiel/App unbekannt", "game/app unknown")) != 0) {
        if (!strcmp(mn.gr[1], T("unbekannter Name", "unknown name"))) return VERB(a, a_kopie_n(a, t, 9), " (", T("Spiel/App unbekannt", "game/app unknown"), ")");
        t = mn.gr[1];
    }   /* NEU 1.0.7: unbekannt -> Kennung bleibt sichtbar */
    if (txt_beginnt(t, VERB(a, T("unbekannter Name", "unknown name"), " ("))) {   /* 30.12.2026: "unbekannter Name" allein sagt nicht, welches - auch hier bleibt die Kennung sichtbar */
        htreffer un = h_mt(a, t, " \\(([A-Z]{4}\\d{5})\\)");
        if (un.ok) return VERB(a, un.gr[1], " (", T("Spiel/App unbekannt", "game/app unknown"), ")");
    }
    t = r_r(a, t, " \\([A-Z]{4}\\d{5}\\)", "");
    t = r_r(a, t, " \\(NPWR\\d{5}_\\d{2}\\)", "");
    t = r_r(a, t, " - (Spiel|game) (noch da|still installed|nicht mehr da|removed).*$", "");
    t = r_r(a, t, VERB(a, " ", sp_alle_rx(a, " (PS4-Spiel)", " (PS4 game)"), ".*$"), "");   /* Prüfung 645: auch übersetzt (es/pt/fr/it) */
    return h_trim(a, t);
}
/* NEU 1.0.8 (Codex-Prüfung 73): Inhalt eines Zusatzes "  [<vorsatz>...]" im Text (Spielname aus dem Abbild "  [Spiel: …]" - 2.1 - oder
 * aus dem PKG "  [PKG: …]" - 2.2). Bis hierher schnitt die Zeile alles ab "  [" ab, die gelesenen Namen kamen nie auf den Bildschirm.
 * Ende: das letzte "]" vor dem nächsten "  [" oder dem Textende. NULL = kein solcher Zusatz. */
static const char *zusatz_von(arena *a, const char *t, const char *vorsatz)
{
    const char *v = VERB(a, "  [", vorsatz), *p = strstr(t, v);
    if (!p) return NULL;
    p += strlen(v);
    const char *naechst = strstr(p, "  ["), *ende = naechst ? naechst : p + strlen(p), *z = NULL;
    for (const char *q = p; q < ende; q++) if (*q == ']') z = q;
    return z && z > p ? a_kopie_n(a, p, (size_t)(z - p)) : NULL;
}
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): Spielname einer Spieldatei oder eines Spiel-Ordners ohne Kachel - ohne die Kennung, die die Suche
 * anhängt ("[Spiel: Marvel's Spider-Man 2 (PPSA03016)]": die Kennung braucht nur die Oberfläche für das Bild) */
static const char *spiel_von(arena *a, const char *t)
{
    const char *sp = zusatz_von(a, t, T("Spiel: ", "game: "));
    return sp ? r_r(a, sp, " \\([A-Z]{4}\\d{5}\\)$", "") : NULL;
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12): was eine PKG-Zeile ist ("Installationsdatei", "Update-Datei 01.04", "Zusatzinhalt-Datei:
 * Bonus", "Zusatzinhalte (120 PKG-Dateien)") und unter welchem Namen sie steht (installiertes Spiel bzw. "<Spiel> · nicht installiert") */
static const char *pkg_was(arena *a, const eintrag *f)
{
    if (f->PkgAnzahl > 1)
        return a_fmt(a, f->PkgArt == PKG_UPDATE ? T("Updates (%d PKG-Dateien)", "Updates (%d PKG files)") : f->PkgArt == PKG_DLC ? T("Zusatzinhalte (%d PKG-Dateien)", "Add-ons (%d PKG files)")
                                                : T("Installationsdateien (%d PKG-Dateien)", "Install files (%d PKG files)"), f->PkgAnzahl);
    const char *v = f->PkgVer ? f->PkgVer : "";
    if (f->PkgArt == PKG_UPDATE) return VERB(a, T("Update-Datei", "Update file"), v[0] ? " " : "", v);
    if (f->PkgArt == PKG_DLC) return VERB(a, T("Zusatzinhalt-Datei", "Add-on file"), v[0] ? ": " : "", v);
    return T("Installationsdatei", "Install file");
}
static const char *pkg_block(arena *a, const eintrag *f)
{
    if (f->ToolKachel) return kern_name(a, f->ToolKachel);
    const eintrag *k = f->PkgOhneSpiel ? f : (f->Begleit && f->Begleit->PkgOhneSpiel) ? f->Begleit : NULL;
    return k && k->BlockName ? k->BlockName : NULL;
}
/* NEU 1.0.9 (#145): was ein Teil einer App in den Ordnern von ProsperoStore ist (kern_suche.c merke_store) */
static const char *store_was(const eintrag *f)
{
    const char *p = f->PfadeBasis.n > 0 ? f->PfadeBasis.e[0] : "";
    if (f->StoreTeil == STORE_BELEG) return T("Beleg von ProsperoStore", "receipt of ProsperoStore");
    if (f->StoreTeil == STORE_FASSUNG) return r_m(p, "/prosperostore/backup/") ? T("Sicherung von ProsperoStore aus einem Update", "backup of ProsperoStore from an update")
                                                                             : T("ältere Fassung, von ProsperoStore aufgehoben", "older version kept by ProsperoStore");
    return r_m(p, "/prosperostore/trash/") ? T("Rest einer Deinstallation durch ProsperoStore", "leftover of an uninstall by ProsperoStore")
                                           : T("angefangener Download von ProsperoStore", "unfinished download of ProsperoStore");
}
/* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 15:23/15:59: in der Liste und auf der Ergebnisseite stand "ps4mount-Daten: CUSA00003 (DRIVECLUB™)" und
 * "Web-Zwischenspeicher: PPSA01650 (YouTube)" - überall sonst steht der Name ohne Kennung): Daten je App im Block der App (MitApp) heißen wie
 * jeder andere Teil "<Name> – <was>". Der Text (Protokoll) behält die Kennung. Ohne bekannten Namen: NULL, die Zeile bleibt wie sie ist. */
static const char *mitapp_name(arena *a, const eintrag *f, const char **was)
{
    if (!f->MitApp) return NULL;
    const char *t = ohne_ort(f);
    if (txt_beginnt(t, "   – ")) t += strlen("   – ");
    const char *d = strstr(t, ": ");
    if (!d || d == t) return NULL;
    /* NEU 1.9 (19.12.2026): ein Kennzeichen hinten ("  [PS5 Cleanup selbst – ...]", Selbstschutz) zählt nicht - sonst stand der
     * Web-Zwischenspeicher von PS5 Cleanup als "Web-Zwischenspeicher: PSCL00002 (PS5 Cleanup)" da */
    htreffer m = h_mt(a, r_r(a, d + 2, "(?:  \\[[^\\]]*\\])+$", ""), "^[A-Z]{4}\\d{5} \\((.+)\\)$");
    if (!m.ok || !strcmp(m.gr[1], T("Spiel/App unbekannt", "game/app unknown")) || !strcmp(m.gr[1], T("unbekannter Name", "unknown name"))) return NULL;   /* 30.12.2026: auch "unbekannter Name" - sonst fehlte die Kennung */
    if (was) *was = a_kopie_n(a, t, (size_t)(d - t));
    /* NEU 1.9 (Konsolentest .102 22.12.2026): der Web-Zwischenspeicher der ELF-Oberfläche (PSCL00002) und der der App (PSCL00001) standen
     * beide als "PS5 Cleanup – Web-Zwischenspeicher" untereinander - der der ELF bekommt " (ELF)" */
    if (was && txt_beginnt(d + 2, "PSCL00002 ")) *was = VERB(a, *was, " (ELF)");
    return h_trim(a, r_r(a, m.gr[1], T(", nicht mehr auf der Konsole$", ", no longer on the console$"), ""));
}
/* NEU 1.3: Teil des Jailbreak-Einstiegs WK Store? 1 = /data/wkal, 2 = /data/autojb-store-only-backup, 0 = nein. Der Block heißt "WK Store",
 * wenn die Sicherung der Datenbank dabei ist (die legt nur WK Store an); nur mit wkal allein "WebKit-Autoloader" (den Ordnernamen nutzt auch
 * dessen Vorlage). */
/* Prüfung 750 (Nachtrag zu Befund 4): Pfad einer Zeile mit genau einem Pfad - eine angehängte "<Programmdatei>.prev" (nachtrag.c
 * prev_zum_programm) zählt nicht mit (wie kern_bloecke.c ein_pfad_ohne_prev). Sonst NULL. Nur Name/Anzeige. */
static const char *art_pfad_ohne_prev(const eintrag *f)
{
    if (f->PfadeBasis.n == 1) return f->PfadeBasis.e[0];
    if (f->PfadeBasis.n != 2) return NULL;
    for (int i = 0; i < 2; i++) {
        const char *p = f->PfadeBasis.e[i], *q = f->PfadeBasis.e[1 - i]; size_t l = strlen(p);
        if (strlen(q) == l + 5 && !strncmp(q, p, l) && !strcasecmp(q + l, ".prev")) return p;
    }
    return NULL;
}
static int wkprog_pfad(const eintrag *f)   /* 3 = richtet WK Store ein, 4 = entfernt ihn wieder (Restore) - nur der Pfad, ohne Jailbreak-Merkmal */
{
    const char *pp = art_pfad_ohne_prev(f);
    if (!f->HochName || !pp || !r_m(pp, JB_WKSTORE_PROG)) return 0;
    /* Codex-Prüfung 527 (3): auch die Programmdatei selbst muss WK_Store[_Restore][_V<Version>].elf heißen - "NetworkTool.elf" im Ordner
     * wk_store_notes oder "WK_Storefront.elf" sind kein WK Store */
    if (!r_m(f->HochName, "(?i)^wk[-_ ]?(autoloader[-_ ]?)?store([-_ ]?restore)?([-_ ]?v?\\d[\\w.]*)?\\.elf$")) return 0;
    return r_m(pp, "(?i)restore[^/]*$") || r_m(f->HochName, "(?i)restore") ? 4 : 3;
}
static int wkstore_teil(const eintrag *f)
{
    if (!f->Jailbreak) return 0;
    { int wp = wkprog_pfad(f); if (wp) return wp; }
    if (f->PfadeBasis.n != 1) return 0;
    if (!strcmp(f->PfadeBasis.e[0], "/user/data/wkal")) return 1;
    if (!strcmp(f->PfadeBasis.e[0], "/user/data/autojb-store-only-backup")) return 2;
    return 0;
}
static const char *wkstore_name(const eintrag *f)
{
    const eintrag *h = f->Begleit ? f->Begleit : f;
    return h->BlockName ? h->BlockName : "WK Store";
}
static const char *zeile_ohne_warnung(arena *a, const eintrag *f)
{
    const char *o = kern_ort_vorsatz(f->Ort), *t = ohne_ort(f);
    { const char *mw = NULL, *mn = mitapp_name(a, f, &mw); if (mn && mn[0] && mw) return VERB(a, o, mn, " – ", mw); }
    if (autoload_liste(f)) {   /* NEU 1.8: "Autoloader-Startliste (ps5_autoloader)" */
        const char *bn = strrchr(f->PfadeBasis.e[0], '/');
        return VERB(a, o, T("Autoloader-Startliste (", "Autoloader start list ("), bn ? bn + 1 : f->PfadeBasis.e[0], ")");
    }
    {   /* NEU 1.3: WK Store (kern_suche.c JB_WKSTORE) - im Block des Einstiegs, was die Zeile ist */
        int wt = wkstore_teil(f);
        if (wt == 1) return VERB(a, o, wkstore_name(f), T(" – Hilfsprogramme (Ordner wkal)", " – helper programs (folder wkal)"));
        if (wt == 2) return VERB(a, o, wkstore_name(f), T(" – Sicherung von Sonys App-Datenbank", " – backup of Sony's app database"));
        if (wt == 3) return VERB(a, o, wkstore_name(f), T(" – Einrichten (", " – setup ("), f->HochName, ")");
        if (wt == 4) return VERB(a, o, wkstore_name(f), T(" – Zurückbauen (", " – removal ("), f->HochName, ")");
    }
    if (f->HochName && kern_selbst_hochgeladen(f)) {   /* NEU 1.3: selbst Hochgeladenes heißt wie seine Programmdatei, dahinter wo es liegt */
        htreffer hv = h_mt(a, f->PfadeBasis.e[0], "^/user/data/([^/]+)/payloads/local/");
        /* 1.9 (da_Chris86 14.12.2026: "warum von pldmgr ?"): in Klammern steht, wo die Datei liegt - lesbar statt des Ordnernamens */
        const char *wo = !hv.ok ? NULL : !strcmp(hv.gr[1], "pldmgr") ? T("im Payload Manager", "in Payload Manager") : hv.gr[1];
        if (f->AblageVon) return VERB(a, o, f->HochName, T(" – Programmdatei von ", " – program file of "), f->AblageVon, wo ? VERB(a, " (", wo, ")") : "");   /* NEU 1.8 */
        return VERB(a, o, f->HochName, T(" – von dir hochgeladen", " – uploaded by you"), wo ? VERB(a, " (", wo, ")") : "");
    }
    if (f->RepoName && f->RepoDatei && f->PfadeBasis.n == 1) {   /* NEU 2.0 (da_Chris86 26.12.2026 22:29): Download eines Verwalters heisst wie seine Programmdatei (wie 1.3 HochName) */
        htreffer hv = h_mt(a, f->PfadeBasis.e[0], "^/user/data/([^/]+)/payloads/repo/");
        const char *wo = !hv.ok ? NULL : !strcmp(hv.gr[1], "pldmgr") ? T("im Payload Manager", "in Payload Manager") : hv.gr[1];
        const char *hz = T("  (heruntergeladen)", "  (downloaded)"); while (*hz == ' ') hz++;
        return VERB(a, o, f->RepoDatei, wo ? VERB(a, " – ", wo, " ") : " ", hz);
    }
    if (f->KrakenId)   /* NEU 1.3: "Krakentest – Spieldatei (Kraken Mount)" - das Spiel selbst, kein Installationsrest */
        return VERB(a, o, f->KrakenName ? f->KrakenName : f->KrakenId, T(" – Spieldatei (", " – game file ("), f->KrakenWer ? f->KrakenWer : "Kraken Mount", ")");
    if (f->PlSpst || f->PlImport) return VERB(a, o, t);   /* NEU 1.0.10: Playden-Spielstände; 2.1: importierte Spiele */
    if (f->StoreTeil) {   /* NEU 1.0.9 (#145): "prosperostore/previous/PPSA99008 – ältere Fassung, ...", ohne Kachel mit dem Namen der App */
        const char *m = strstr(t, "  ["), *app = f->ToolKachel ? NULL : zusatz_von(a, t, T("App: ", "app: "));
        return VERB(a, o, m ? a_kopie_n(a, t, (size_t)(m - t)) : t, " – ", store_was(f), app ? VERB(a, " – ", r_r(a, app, " \\([A-Z]{4}[0-9]{5}\\)$", "")) : "");
    }
    switch (f->Art) {
    case ART_PAKET_DATEI: {  /* NEU 1.0.8 (Befund 12): unter seinem Spiel "<Spiel> – Update-Datei 01.04", sonst wie bisher mit dem Dateinamen */
        if (f->PkgArt) {
            const char *b = pkg_block(a, f);
            /* NEU 1.0.8 (PS5-Test 07.11.2026): Nummer nicht lesbar (steht nur wegen ihres Ordners hier) - der Dateiname sagt mehr als "Installationsdatei" */
            if (b && b[0] && !f->PkgId && f->PfadeBasis.n == 1) return VERB(a, o, b, " – ", h_blatt(a, f->PfadeBasis.e[0]));
            if (b && b[0]) return VERB(a, o, b, " – ", pkg_was(a, f));
            if (f->PkgAnzahl > 1) return VERB(a, o, f->PkgTitel && f->PkgTitel[0] ? f->PkgTitel : f->PkgId, " – ", pkg_was(a, f));
        }
        const char *m = strstr(t, "  [");
        const char *pk = zusatz_von(a, t, "PKG: ");   /* NEU 1.0.8: Spielname aus dem PKG (2.2) */
        return VERB(a, o, m ? a_kopie_n(a, t, (size_t)(m - t)) : t, pk ? VERB(a, " – PKG: ", pk) : "");
    }
    case ART_SPIEL:          return VERB(a, o, name_von(a, t, NULL), T(" – Spiel", " – game"));
    case ART_APP:            return VERB(a, o, name_von(a, t, NULL), T(" – App", " – app"));
    case ART_UPDATE:         return VERB(a, o, name_von(a, t, NULL), T(" – Update", " – Update"));   /* Prüfung 722 P3-5 */
    case ART_DLC: {
        int p = txt_index(t, T(" - Zusatzinhalt: ", " - add-on: "));
        return VERB(a, o, name_von(a, t, NULL), T(" – Zusatzinhalt", " – add-on"), p >= 0 ? VERB(a, ": ", t + p + strlen(T(" - Zusatzinhalt: ", " - add-on: "))) : "");
    }
    case ART_SM_KACHEL:      return VERB(a, o, name_von(a, t, NULL), T(" – ShadowMount-Kachel", " – ShadowMount tile"));
    case ART_SM_DATEI:       return VERB(a, o, name_von(a, t, NULL), playden_starter(f) ? T(" – Starter (Playden)", " – launcher (Playden)") : T(" – Spieldatei", " – game file"));
    case ART_SM_TOT:         return VERB(a, T("Kachel ohne Spiel: ", "Tile without game: "), name_von(a, t, NULL));
    case ART_ABBILD: {       /* NEU 1.0.8: Spielname aus dem Abbild (2.1) vorne, der Dateiname dahinter */
        /* NEU 1.0.10 (da_Chris86 14.11.2026 07:58, Codex-Pruefung 260): PS3-ISO - der Spielname ohne Kennung und Endung, davor was es ist */
        if (f->BlockName && (strstr(t, "[PS3-Spiel, ISO]") || strstr(t, "[PS3 game, ISO]") || strstr(t, T("[PS3-Spiel, ISO]", "[PS3 game, ISO]")))) return VERB(a, o, T("PS3-Spiel (ISO): ", "PS3 game (ISO): "), f->BlockName);
        const char *sp = spiel_von(a, t);
        return sp ? VERB(a, o, T("Spieldatei ohne Kachel: ", "Game file without tile: "), sp, " (", name_von(a, t, NULL), ")")
                  : VERB(a, o, T("Spieldatei ohne Kachel: ", "Game file without tile: "), name_von(a, t, NULL));
    }
    case ART_SPIELSTAND:     return VERB(a, name_von(a, t, T("Spielstand ", "Saved data ")), T(" – Spielstände", " – saved data"));
    case ART_TR_FORTSCHRITT: return VERB(a, name_von(a, t, T("Trophäen-Fortschritt: ", "Trophy progress: ")), T(" – dein Trophäen-Fortschritt", " – your trophy progress"),
                                         f->ListeNr > 0 ? a_fmt(a, T(" (Liste %d)", " (list %d)"), f->ListeNr) : "",
                                         zusatz_von(a, t, T("Kopie: ", "copy: ")) ? T(" (Kopie)", " (copy)") : "");   /* NEU 1.0.8: "<Liste>_BK" */
    case ART_TR_ZAEHLER:     return T("Trophäen-Gesamtzähler", "Trophy totals");
    case ART_TR_LISTE:
    case ART_TR_LISTE_REST:  return VERB(a, name_von(a, t, T("Trophäen-Liste: ", "Trophy list: ")), T(" – Trophäen-Liste", " – trophy list"),
                                         f->ListeNr > 0 ? a_fmt(a, " %d", f->ListeNr) : "");   /* NEU 1.0.7 (02.11.2026): mehrere Listen eines Spiels */
    case ART_TOOL_KACHEL:    return VERB(a, name_von(a, t, T("Tool-Kachel: ", "Tool tile: ")), T(" – Kachel", " – tile"));
    case ART_SPIEL_SICHERUNG: { const char *m = strstr(t, "  ["); return VERB(a, o, T("Spiel-Sicherung: ", "Game backup: "), m ? a_kopie_n(a, t, (size_t)(m - t)) : t); }
    case ART_JAILBREAK: {
        const char *w = kern_jb_weg_eintrag(f);
        const char *n = txt_beginnt(t, T("Spielstand ", "Saved data ")) ? VERB(a, name_von(a, t, T("Spielstand ", "Saved data ")), T(" – Spielstand", " – saved data"))
                      : txt_beginnt(t, T("Browserspeicher", "Browser storage")) ? T("Browserspeicher", "Browser storage")
                      /* NEU 1.0.8 (Befund 14): die Kachel eines Jailbreak-Tools wie jede Tool-Kachel ("WebKit Autoloader v0.4.0 – Kachel") - sie ist
                       * jetzt Kopf eines Blocks mit ihren ELF-Dateien, bis hier stand "Tool-Kachel: " im Namen */
                      : (txt_beginnt(t, T("Tool-Kachel: ", "Tool tile: "))) ? VERB(a, name_von(a, t, T("Tool-Kachel: ", "Tool tile: ")), T(" – Kachel", " – tile"))
                      : txt_beginnt(t, T("App-Daten eines Jailbreak-Einstiegs: ", "App data of a jailbreak entry: ")) ? VERB(a, name_von(a, t, T("App-Daten eines Jailbreak-Einstiegs: ", "App data of a jailbreak entry: ")), T(" – App-Daten", " – app data"))
                      : f->SmDatei ? VERB(a, name_von(a, t, NULL), T(" – Spieldatei", " – game file"))
                      : (f->Quelle && f->Quelle[0]) ? VERB(a, name_von(a, t, NULL), T(" – ShadowMount-Kachel", " – ShadowMount tile"))
                      : name_von(a, r_r(a, t, " - (Spiel|game)(  \\[.*)?$", ""), NULL);
        return VERB(a, o, n, w ? VERB(a, T(" – Jailbreak-Start: ", " – jailbreak start: "), w) : T(" – Jailbreak-Start", " – jailbreak start"));
    }
    case ART_TOOL_DATEN: case ART_TOOL_DATEN_WICHTIG: {
        arena *b = arena_neu();
        const char *dn = daten_ordner(b, f), *w = f->WichtigLeer ? NULL : wichtig_von(f, dn);   /* NEU 1.0.8 (Befund 2): leer - nur "Einstellungen" */
        /* NEU 1.0.7 (03.11.2026): eine einzelne Datei des Tools (whitelist.txt, ps5upload_startup.log) heißt einfach wie sie heißt */
        bool datei = dn && h_m(dn, "\\.[A-Za-z0-9]{1,8}$");
        const char *r = datei ? (w ? VERB(a, a_kopie(a, dn), " – ", a_kopie(a, w)) : a_kopie(a, dn))
                      : dn ? VERB(a, a_kopie(a, dn), w ? VERB(a, f->WichtigEigen ? " – " : T(" – Einstellungen und ", " – settings and "), a_kopie(a, w)) : T(" – Einstellungen", " – settings"))
                      : VERB(a, o, name_von(a, t, "   – "));
        /* 1.0.9 (PS5-Test 09.11.2026 19:39): /data/user des Patch Managers - der Ordnername "user" sagt nichts, Einstellungen liegen darin
         * keine (nur patches und patch_backup): nur, was es ist */
        if (dn && !datei && !strcmp(dn, "user") && w) r = T("Deine Spiel-Patches und ihre Sicherungen", "Your game patches and their backups");
        /* NEU 1.3 (21.11.2026, db_kopie_im_ordner): Ordner ohne Programm mit einer Kopie von Sonys App-Datenbank - sagen, was es ist */
        if (dn && !datei && !f->ToolKachel && kern_db_sicherung(f)) r = VERB(a, a_kopie(a, dn), T(" – Sicherung von Sonys App-Datenbank", " – backup of Sony's app database"));
        /* NEU 1.6 (Prüfung 630): Rest eines aufgeklappten Programmordners - sein eigener Pfad ("azahar/sdmc"), dahinter was darin ist */
        if (f->RestVon && f->PfadeBasis.n > 0 && !strncmp(f->PfadeBasis.e[0], "/user/data/", 11)) {
            const char *rel = f->PfadeBasis.e[0] + 11;
            r = w ? VERB(a, a_kopie(a, rel), " – ", a_kopie(a, w)) : a_kopie(a, rel);
        }
        const char *pp = f->ToolOrdner ? f->ToolOrdner : f->RestVon ? f->RestVon : f->PfadeBasis.n > 0 ? f->PfadeBasis.e[0] : "";
        if (f->EtaLeer) r = VERB(a, a_kopie(a, dn ? dn : "etaHEN"), " – ", T("leerer Ordner", "empty folder"));   /* NEU 1.9 (Regel 1c, kern_suche.c) */
        if (f->SammelName) r = a_kopie(a, f->SammelName);   /* NEU 1.6 (Prüfung 628): Sammel-Eintrag mehrerer Dateien - nicht der Name der ersten */
        const char *app = (dn && !f->ToolKachel && (!f->SammelName || f->AusOrdner) && r_m(pp, "^/user/data/[^/]+$")) ? kern_bekannte_app(dn, NULL, NULL) : NULL;   /* NEU 1.0.9 (#146): ohne ihre Kachel - wem es gehört (nur /data/<Ordner>, Codex-Prüfung 137) */
        if (!app && dn && !f->ToolKachel && !f->SammelName && r_m(pp, "^/user/data/homebrew/[^/]+$")) app = kern_hb_app(dn, NULL, NULL);   /* NEU 1.9: ohne ihre Kachel - App-Ordner in /data/homebrew (HB_DATEN) */
        if (app) r = f->Erkannt ? (f->BelegId ? r : VERB(a, r, T(" – erkannt, nicht bewiesen", " – detected, not proven")))   /* 1.9: belegt über die Kennung */   /* im Block der App: der Name steht darüber */
                   : f->Begleit ? r   /* NEU 1.3: steht im Block seines Programms (payload_dateien) - der Name steht darüber */
                               : VERB(a, r, T(" – gehört zu ", " – belongs to "), app);
        else if (f->Erkannt && f->Begleit && !f->BelegId) r = VERB(a, r, T(" – erkannt, nicht bewiesen", " – detected, not proven"));   /* Codex-Prüfung 584 (P3) */
        arena_frei(b);
        return r;
    }
    case ART_USB_KOPIE: {    /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53): was darin liegt ("USB-Laufwerk – PS5 – deine Screenshots und Videos") */
        const char *m = strstr(t, "  [");
        if (f->UsbKopie == USB_KOPIE_WINDOWS)   /* NEU 1.5 (Muxi 03.12.2026) */
            return VERB(a, o, m ? a_kopie_n(a, t, (size_t)(m - t)) : t, T(" – Bruchstücke aus einer Windows-Laufwerksreparatur", " – fragments from a Windows drive repair"));
        return VERB(a, o, m ? a_kopie_n(a, t, (size_t)(m - t)) : t, T(" – deine ", " – your "), usb_kopie_was(a, f));
    }
    default: {
        const char *m = strstr(t, "  [");
        const char *pk = f->Art == ART_PAKET_DATEI ? zusatz_von(a, t, "PKG: ") : NULL;   /* NEU 1.0.8: Spielname aus dem PKG (2.2) */
        return VERB(a, o, m ? a_kopie_n(a, t, (size_t)(m - t)) : t, pk ? VERB(a, " – PKG: ", pk) : "");
    }
    }
}

/* Kasten unter der Liste: "Was passiert danach?" mit den Recherche-Ergebnissen (Textliste, Abschnitt "Was die Recherche
 * zusätzlich ergeben hat"). Belege: doku/recherche_*_2026-10-31.md */
/* NEU 1.0.7 (PS5-Test 02.11.2026, Red Dead Redemption 2): kaputte Zusatzinhalt-Angaben deutlich in Zeile und Erklärung */
/* NEU 1.0.8 (Arbeitsplan 2.4): dasselbe Spiel mehr als einmal auf der Konsole (kern_suche.c doppelte_spiele) - kurz, wo die anderen Kopien liegen */
static const char *ort_dativ(int ort)
{
    switch (ort) { case ORT_M2: return T("auf der M.2-SSD", "on the M.2 SSD"); case ORT_ERW: return T("auf dem erweiterten Speicher", "on the extended storage");
                   case ORT_USB_LAUFWERK: return T("auf dem USB-Laufwerk", "on the USB drive"); }
    return T("auf der internen SSD", "on the internal SSD");
}
const char *kern_doppelt_text(arena *a, const eintrag *f)
{
    if (f->Doppelt.n == 0) return "";
    const char *t = "", *w[8]; int nw = 0;
    for (int i = 0; i < f->Doppelt.n && nw < 8; i++) {
        const eintrag *o = f->Doppelt.e[i];
        bool inst = ist_teil(o, "Spiel") && !(o->Quelle && o->Quelle[0]);
        const char *x = o->PkgArt && o->Ort == f->Ort ? T("auch auf einem anderen USB-Laufwerk", "also on another USB drive")   /* Codex-Prüfung 83: zwei USB-Laufwerke */
                      : o->PkgArt ? VERB(a, T("auch ", "also "), ort_dativ(o->Ort))   /* NEU 1.0.8 (Befund 12): dieselbe PKG-Datei auf einem anderen Speicher */
                      : VERB(a, inst ? T("auch installiert ", "also installed ") : T("auch als Spieldatei ", "also as game file "), ort_dativ(o->Ort));
        bool schon = false; for (int j = 0; j < nw; j++) if (!strcmp(w[j], x)) schon = true;
        if (!schon) { w[nw++] = x; t = VERB(a, t, t[0] ? ", " : "", x); }
    }
    return VERB(a, T(" – doppelt: ", " – duplicate: "), t);
}
static const char *zeile_bauen(arena *a, const eintrag *f)
{
    const char *z = VERB(a, zeile_ohne_warnung(a, f), kern_doppelt_text(a, f));
    /* NEU 1.1 (da_Chris86 16.11.2026 15:54, Bild der Spielstände: "[mit privaten Daten]" stand am Namen und darunter noch einmal): das
     * Kennzeichen aus kern_privat.c bleibt im Text (Protokoll), in der Zeile steht es nur einmal, hinten als " – mit privaten Daten" */
    if (f->Privat) z = VERB(a, r_r(a, z, T("  \\[mit privaten Daten\\]", "  \\[with private data\\]"), ""), T(" – mit privaten Daten", " – with private data"));   /* NEU 1.0.9 (kern_privat.c) */
    /* NEU 1.9: ein Ordner ohne Besitzer, der in seinen eigenen Dateien sein Programm nennt (kern_suche.c selbst_name) - der Name dazu */
    if (f->SelbstName && !f->Begleit && !f->ToolKachel) z = VERB(a, z, T(" – stammt laut seinen Dateien von ", " – according to its files from "), f->SelbstName);
    if (f->KontoNr > 0) z = VERB(a, z, " – ", a_fmt(a, T("Konto %d", "account %d"), f->KontoNr));   /* NEU 2.0 (Punkt 9 d) */
    return f->SidKaputt > 0 ? VERB(a, z, T(" – ACHTUNG: kaputte Zusatzinhalt-Angaben", " – WARNING: broken add-on entries")) : z;
}
const char *kern_zeile(arena *a, const eintrag *f) { const abfall m = abfall_an(); return abfall_aus(m, a, zeile_bauen(m.a, f)); }   /* F-111 */
/* NEU 2.0 (Arbeitsplan Punkt 9 d): für Fernseher, App und Browser - " – Konto N" wird zum Namen des Kontos. Das Protokoll nimmt kern_zeile
 * bzw. den Text und bekommt so nie einen Namen. Ohne Namen (PC, Abfrage fehlgeschlagen) bleibt "Konto N" stehen. */
const char *(*kern_konto_name)(const char *konto) = NULL;
/* NEU 2.0 (B8, .24 25.12.2026: Sichern/Zurückholen zeigte "Konto 1/2/3"): gespeicherter Text einer Sicherung (Protokoll-Form) für den
 * Bildschirm - " – Konto N" wird zum Namen des Kontos, das im Schlüssel steht (/user/home/<8 Hex>/). Sonst bleibt der Text. */
const char *kern_text_konto(arena *a, const char *text, const char *schluessel)
{
    if (!text || !schluessel || !kern_konto_name) return text;
    const char *h = strstr(schluessel, "/user/home/");
    if (!h || strlen(h) < 20 || h[19] != '/') return text;
    char id[9]; memcpy(id, h + 11, 8); id[8] = 0;
    if (strspn(id, "0123456789abcdef") != 8) return text;
    const char *n = kern_konto_name(id);
    if (!n || !n[0]) return text;
    const char *kw = T("Konto ", "account ");
    for (const char *p = strstr(text, " – "); p; p = strstr(p + 1, " – ")) {
        const char *q = p + strlen(" – ");
        int nr = 0, l = 0;
        if (strncmp(q, kw, strlen(kw))) continue;
        q += strlen(kw);
        while (q[l] >= '0' && q[l] <= '9') { nr = nr * 10 + q[l] - '0'; l++; }
        if (nr > 0) return VERB(a, a_kopie_n(a, text, (size_t)(p - text)), " – ", n, q + l);
    }
    return text;
}
static const char *zeile_anzeige_bauen(arena *a, const eintrag *f)
{
    const char *z = kern_zeile(a, f);
    if (f->KontoNr <= 0 || !f->Konto || !kern_konto_name) return z;
    const char *n = kern_konto_name(f->Konto);
    if (!n || !n[0]) return z;
    const char *kz = VERB(a, " – ", a_fmt(a, T("Konto %d", "account %d"), f->KontoNr));
    const char *p = strstr(z, kz);
    size_t kl = strlen(kz);
    if (!p || (p[kl] >= '0' && p[kl] <= '9')) return z;
    return VERB(a, a_kopie_n(a, z, (size_t)(p - z)), " – ", n, p + kl);
}
const char *kern_zeile_anzeige(arena *a, const eintrag *f) { const abfall m = abfall_an(); return abfall_aus(m, a, zeile_anzeige_bauen(m.a, f)); }   /* F-111 */
/* NEU 1.0.8 (Arbeitsplan 2.6): nur der Name des Spiels, der App oder des Tools - für A–Z und die zugeklappte Zeile einer App in der neuen
 * Auswahl ("Orbit Store", nicht "Orbit Store – Kachel"). Ohne Ort vorne; was keinen eigenen Namen hat, heißt wie seine Zeile. */
static const char *name_bauen(arena *a, const eintrag *f)
{
    const char *t = ohne_ort(f);
    { const char *mn = mitapp_name(a, f, NULL); if (mn && mn[0]) return mn; }   /* NEU 1.3: Daten je App heißen wie die App */
    if (autoload_liste(f)) return T("Autoloader-Startliste", "Autoloader start list");   /* NEU 1.8 */
    if (wkstore_teil(f)) return wkstore_name(f);   /* NEU 1.3 */
    if (f->HochName && kern_selbst_hochgeladen(f)) return f->HochName;   /* NEU 1.3 */
    if (f->RepoName && f->RepoDatei && f->PfadeBasis.n == 1) return f->RepoDatei;   /* NEU 2.0 (26.12.2026): Download - Name der Programmdatei */
    switch (f->Art) {
    case ART_ABBILD: { const char *sp = spiel_von(a, t); return sp ? sp : name_von(a, t, NULL); }
    case ART_PAKET_DATEI: {  /* der Name aus dem PKG ohne Nummer und Art ("Spiel Eins (CUSA30001), Update 01.05" -> "Spiel Eins") */
        if (f->PkgArt) {   /* NEU 1.0.8 (Befund 12): der Name des Blocks, in dem die Datei steht */
            const char *b = pkg_block(a, f);
            if (b && b[0]) return b;
            if (f->PkgAnzahl > 1) return f->PkgTitel && f->PkgTitel[0] ? f->PkgTitel : f->PkgId;
        }
        const char *pk = zusatz_von(a, t, "PKG: ");
        if (pk) { const char *k = r_r(a, pk, " \\([A-Z]{4}\\d{5}\\)(, .*)?$", ""); k = r_r(a, k, VERB(a, "(?:", sp_alle_rx(a, ", Update", ", update"), "|", sp_alle_rx(a, ", Zusatzinhalt", ", add-on"), ").*$"), "");   /* 1.7: alle Sprachen */ if (k[0]) return h_trim(a, k); }
        break;
    }
    case ART_SPIEL: case ART_APP: case ART_UPDATE: case ART_DLC: case ART_SM_KACHEL: case ART_SM_DATEI: case ART_SM_TOT:
        return name_von(a, t, NULL);
    case ART_SPIELSTAND:     return name_von(a, t, T("Spielstand ", "Saved data "));
    case ART_TR_FORTSCHRITT: return name_von(a, t, T("Trophäen-Fortschritt: ", "Trophy progress: "));
    case ART_TR_LISTE:
    case ART_TR_LISTE_REST:  return name_von(a, t, T("Trophäen-Liste: ", "Trophy list: "));
    case ART_TOOL_KACHEL:    return name_von(a, t, T("Tool-Kachel: ", "Tool tile: "));
    case ART_JAILBREAK:      /* NEU 1.0.8 (4.3): ohne " – Spielstand" und " – Jailbreak-Start: …" - das steht in der Zeile */
        if (txt_beginnt(t, T("Spielstand ", "Saved data "))) return name_von(a, t, T("Spielstand ", "Saved data "));
        if (txt_beginnt(t, T("Browserspeicher", "Browser storage"))) return T("Browserspeicher", "Browser storage");
        if (txt_beginnt(t, T("Tool-Kachel: ", "Tool tile: "))) return name_von(a, t, T("Tool-Kachel: ", "Tool tile: "));   /* NEU 1.0.8 (Befund 14) */
        if (txt_beginnt(t, T("App-Daten eines Jailbreak-Einstiegs: ", "App data of a jailbreak entry: "))) return name_von(a, t, T("App-Daten eines Jailbreak-Einstiegs: ", "App data of a jailbreak entry: "));
        if (f->SmDatei || (f->Quelle && f->Quelle[0])) return name_von(a, t, NULL);
        return name_von(a, r_r(a, t, " - (Spiel|game)(  \\[.*)?$", ""), NULL);
    default: break;
    }
    const char *z = zeile_ohne_warnung(a, f), *o = kern_ort_vorsatz(f->Ort);
    if (o[0] && txt_beginnt(z, o)) z += strlen(o);
    /* NEU 1.1 (da_Chris86 16.11.2026 15:54): das Kennzeichen "[mit privaten Daten]" gehört nie zum Namen; Spielstände eines Playden-Spiels
     * heißen wie das Spiel ("Hitman: Sniper Challenge", darunter "Spielstände und Einstellungen (Playden)") - wie bei PS4/PS5-Spielständen */
    z = r_r(a, z, T("  \\[mit privaten Daten\\]", "  \\[with private data\\]"), "");
    if (f->PlSpst) {
        const char *s = r_r(a, z, T(" – (Spielstände und Einstellungen|Sicherung der Spielstände) \\(Playden.*$", " – (saves and settings|backup of the saves) \\(Playden.*$"), "");
        if (s[0] && strcmp(s, z) != 0) z = s;
    }
    return z;
}
const char *kern_name(arena *a, const eintrag *f) { const abfall m = abfall_an(); return abfall_aus(m, a, name_bauen(m.a, f)); }   /* F-111 */
static const char *art_info_basis(arena *a, const eintrag *f);
const char *kern_art_info(arena *a, const eintrag *f)
{
    if (f->KrakenId) {   /* NEU 1.3 (Wächter 18.11.2026): Kraken Mount (bzw. TITAN CORE) startet das Spiel ohne Installation direkt aus dieser Datei bzw. diesem Ordner */
        const char *w = f->KrakenWer ? f->KrakenWer : "Kraken Mount";
        return VERB(a, T("Das ist kein Rest einer Installation, sondern das Spiel selbst: ", "This is not a leftover of an installation but the game itself: "), w,
                    T(" startet es direkt aus dieser Datei. Gelöscht ist sie endgültig weg – die Kachel nimmt ", " starts it directly from this file. Once deleted it is gone for good – "), w,
                    T(" danach von selbst aus dem Menü.", " then removes the tile from the menu by itself."));
    }
    if (f->SonyKachel)   /* E-2712-24 */
        return T("Sonys Kachel für ein Programm, das nicht heruntergeladen ist. Gelöscht wird nur die Kachel, danach steht sie nicht mehr im Menü. Ohne PSN bekommst du sie womöglich nicht zurück.",
                 "Sony's tile for a program that has not been downloaded. Only the tile is deleted; it is then no longer in the menu. Without PSN you may not get it back.");
    if (autoload_liste(f))   /* NEU 1.8 (da_Chris86 09.12.2026; Belege: README itsPLK/ps5-unified-autoloader, ps5-y2jb-autoloader) */
        return T("Die Startliste für Autoloader (Y2JB, BD-JB, Lua, WebKit, PS5 LiteJB): autoload.txt und die Payloads, die nach dem Jailbreak von selbst starten. Der Jailbreak läuft auch ohne sie – deine Payloads startest du dann selbst. Gelöscht sind deine Liste und die Payloads darin weg.",
                 "The start list for autoloaders (Y2JB, BD-JB, Lua, WebKit, PS5 LiteJB): autoload.txt and the payloads that start by themselves after the jailbreak. The jailbreak works without it too – you then start your payloads yourself. Once deleted, your list and the payloads in it are gone.");
    const char *i = art_info_basis(a, f);
    if (f->PkgOffen)   /* Codex-Prüfung 90 */
        i = VERB(a, i ? i : "", i && i[0] ? "\n\n" : "",
                 T("Nach PKG-Dateien konnte PS5 Cleanup hier nicht suchen (zu viele Dateien, zu tief verschachtelt oder nicht lesbar). Vielleicht sind welche darin – darum nur einzeln wählbar. Gelöscht ist alles darin endgültig weg.",
                   "PS5 Cleanup could not look for PKG files here (too many files, nested too deep or not readable). There may be some in it – so it can only be selected individually. Once deleted, everything in it is gone for good."));
    if (f->Doppelt.n > 0)   /* NEU 1.0.8 (Arbeitsplan 2.4) */
        i = VERB(a, i ? i : "", i && i[0] ? "\n\n" : "", f->PkgArt
                 ? T("Doppelt: Eine Datei mit gleichem Namen und gleicher Größe liegt auch auf einem anderen Speicher (wo, steht in der Zeile). Löschst du eine, bleibt die andere.",
                     "Duplicate: a file with the same name and size is also on another storage (the row shows where). If you delete one, the other one stays.")
                 : T("Doppelt: Dieses Spiel liegt mehr als einmal auf der Konsole (wo, steht in der Zeile). Löschst du eine Kopie, bleibt die andere.",
                     "Duplicate: this game is on the console more than once (the row shows where). If you delete one copy, the other one stays."));
    if (f->Privat)   /* NEU 1.0.9 (da_Chris86 08.11.2026 08:20: "der User muss auch sehen, was passiert") */
        i = VERB(a, i ? i : "", i && i[0] ? "\n\n" : "",
                 T("Private Daten: Das Programm hat hier Ordner angelegt, in die nur es selbst darf. Zum Lesen und Löschen wechselt PS5 Cleanup kurz auf seinen Benutzer und sofort zurück (welche Ordner: siehe Protokoll).",
                   "Private data: the app created folders here that only it may open. To read and delete them, PS5 Cleanup briefly switches to the app's user and right back (which folders: see the log)."));
    if (f->SidKaputt <= 0) return i;
    return VERB(a, i ? i : "", T("\n\nACHTUNG: Dieses Spiel hat kaputte Angaben zu Zusatzinhalten. Daran kann die PS5 abstürzen und sich ausschalten – auch wenn das Spiel gar nicht läuft. Abhilfe: mit PS5 Cleanup löschen (es repariert die Angaben vorher, sonst bricht Sonys Deinstallation ab) und mit einem unveränderten Update neu installieren.",
                                 "\n\nWARNING: This game has broken add-on entries. They can make the PS5 crash and switch off – even if the game is not running. Fix: delete it with PS5 Cleanup (it repairs the entries first, otherwise Sony's uninstall aborts) and reinstall it with an unmodified update."));
}
/* NEU 1.5 (PS5-Test da_Chris86 03.12.2026: ein Screenshot vom Startbildschirm hieß richtig „Systemmenü“, stand aber als „Aufnahmen dieses
 * Spiels“ und „1 Spiel mit Aufnahmen“ da): Aufnahmen mit einer Kennung des Systemmenüs (NPXS…, kern_suche.c galerie_name) - kein Spiel */
static bool aufnahmen_systemmenue(const eintrag *f) { return f->Art == ART_AUFNAHMEN && f->Text && strstr(f->Text, "(NPXS") != NULL; }
static const char *art_info_basis(arena *a, const eintrag *f)
{
    if (f->PlImport) {   /* NEU 2.1 (F-135) */
        const char *pi = T("Ein PC-Spiel, das du selbst in Playden importiert hast. Hier liegen seine Dateien. Neu herunterladen kannst du es nicht – hast du keine eigene Kopie, ist es danach endgültig weg.",
                 "A PC game you imported into Playden yourself. These are its files. You can't download it again – without a copy of your own it is gone for good afterwards.");
        return kern_pl_eigener_ordner(f) ? VERB(a, pi, T(" Willst du die Dateien behalten, nimm nur hier den Haken weg: Dann gehen nur die Kachel und der Eintrag in Playden.",
                 " To keep the files, untick only this entry: then only the tile and the entry in Playden are removed.")) : pi;
    }
    if (f->PlSpst)   /* NEU 1.0.10 (da_Chris86 12.11.2026 15:25) */
        return f->PlSpst[0]
            ? T("Spielstände und Einstellungen dieses PC-Spiels aus Playden. Löschst du nur das Spiel, bleiben sie (wie bei PS5-Spielen). Gelöscht sind sie endgültig weg, außer Steam Cloud hat sie gesichert.",
                "Saves and settings of this PC game from Playden. If you delete only the game, they stay (like with PS5 games). Once deleted they are gone for good unless Steam Cloud has backed them up.")   /* 1.1 (16.11.2026): kürzer - passte nicht in den Kasten */
            : T("Spielstände und Einstellungen eines PC-Spiels, das du über Playden schon deinstalliert hast. Installierst du es dort neu, sind sie wieder da. Gelöscht sind sie endgültig weg, außer Steam Cloud hat sie gesichert.",
                "Saves and settings of a PC game you already uninstalled via Playden. Reinstall it there and they are back. Once deleted they are gone for good unless Steam Cloud has backed them up.");
    if (playden_daten(f))   /* NEU 1.0.10 (da_Chris86 14.11.2026 19:51) */
        return T("Achtung: Das sind Playdens eigene Daten – Anmeldung, Spieleliste und Einstellungen. Danach startet Playden nicht mehr, bis du es neu einrichtest. Für ein einzelnes Spiel diesen Eintrag nicht anhaken.",
                 "Warning: this is Playden's own data – sign-in, game list and settings. Afterwards Playden no longer starts until you set it up again. To delete a single game, do not tick this entry.");
    if (playden_starter(f))
        return T("Der Starter dieses Spiels, den Playden bei der Installation angelegt hat. Nichts Eigenes darin – deine Spielstände stehen in einer eigenen Zeile. Ohne ihn startet das Spiel nicht mehr; Playden legt ihn bei einer neuen Installation wieder an.",
                 "The launcher Playden created for this game when installing it. Nothing of your own in it – your saves have their own line. Without it the game no longer starts; Playden creates it again when you reinstall.");
    if (f->StoreTeil)   /* NEU 1.0.9 (#145) */
        return f->StoreTeil == STORE_FASSUNG
            ? T("Die vorige Fassung dieser App samt allem, was darin lag – auch Spiele, BIOS-Dateien und alles andere, was du selbst hineingelegt hattest. ProsperoStore hebt sie bei einem Update auf; die App selbst braucht sie nicht. Gelöscht ist sie endgültig weg.",
                "The previous version of this app with everything that was in it – including games, BIOS files and anything else you put there yourself. ProsperoStore keeps it on an update; the app itself does not need it. Once deleted, it is gone for good.")
            : f->StoreTeil == STORE_BELEG
            ? T("Der Beleg, mit dem sich ProsperoStore merkt, dass er diese App installiert hat. Er gehört zur App – ohne die App braucht ihn niemand. Es geht nichts verloren.",
                "The receipt ProsperoStore uses to remember that it installed this app. It belongs to the app – without the app nobody needs it. Nothing is lost.")
            : T("Ein Rest von ProsperoStore: ein angefangener Download oder eine App, die er nicht fertig gelöscht hat. Es geht nichts verloren.",
                "A leftover of ProsperoStore: an unfinished download or an app it did not finish deleting. Nothing is lost.");
    switch (f->Art) {
    /* 2.0 (da_Chris86 26.12.2026: "ein Store-Spiel lade ich im Jailbreak nicht mehr runter"): kein Neuladen aus dem PS Store mehr versprechen */
    case ART_SPIEL: if (f->NurKachel) return T("Im Ordner dieses Spiels liegt keine Spieldatei, nur die Kachel mit ihren Bildern und Angaben. Gelöscht wird nur das. Zum Spielen musst du das Spiel wieder installieren oder einbinden.",
                                               "The folder of this game holds no game file, only the tile with its images and information. Only that is deleted. To play, you have to install or mount the game again.");
                    return T("Spiel und Kachel samt Update und Zusatzinhalten – immer zusammen. Spielstände, Trophäen und Aufnahmen bleiben. Zum Spielen neu installieren – mit der Installationsdatei oder von der Disc.",
                             "Game and tile with update and add-ons – always together. Saved data, trophies and captures stay. To play again, reinstall it – with the install file or from the disc.");   /* 27.12.2026: kürzer; "nur bis Firmware 11.60" stimmt nicht mehr (GTA VI als fPKG läuft auf der .43 mit 14.23) */
    case ART_APP: return T("App und Kachel samt ihren Daten. Zum Benutzen neu installieren – mit der Installationsdatei. Danach musst du dich in der App neu anmelden.",
                           "App and tile with their data. To use it again, reinstall it – with the install file. Afterwards you have to sign in to the app again.");
    case ART_UPDATE: case ART_DLC: if (APP_TEIL(f)) return T("Geht nur zusammen mit der App weg – wähle dafür die App.", "Goes only together with the app – select the app for that.");
                                   return T("Geht nur zusammen mit dem Spiel weg – ob das Spiel ohne Update oder Zusatzinhalt noch startet, ist nicht sicher.",
                                            "Goes only together with the game – it is not certain the game still starts without its update or add-on.");
    case ART_SM_KACHEL: case ART_SM_TOT:   /* NEU 1.5 (Muxi): mit Update/Zusatzinhalten ehrlich sagen, dass die nicht wiederkommen */
        if (sm_zusatz(f)) return T("Die Kachel samt Update und Zusatzinhalten. Die Spieldatei bleibt, und ShadowMount legt die Kachel wieder an – Update und Zusatzinhalte aber nicht: Die sind danach endgültig weg.",
                                   "The tile with its update and add-ons. The game file stays and ShadowMount creates the tile again – but not the update and add-ons: those are gone for good afterwards.");
        if (f->Art == ART_SM_TOT) return T("Nur die Kachel, die Spieldatei wird nie angefasst. Ist die Spieldatei wieder erreichbar, legt ShadowMount die Kachel beim nächsten Start wieder an.",
                              "Only the tile, the game file is never touched. Once the game file is reachable again, ShadowMount creates the tile again on its next start.");
        return T("Nur die Kachel. Die Spieldatei bleibt – ShadowMount legt die Kachel beim nächsten Start wieder an, solange die Spieldatei in einem seiner Suchordner liegt.",
                                 "Only the tile. The game file stays – ShadowMount creates the tile again on its next start as long as the game file is in one of its scan folders.");
    case ART_SM_DATEI: return T("Die Spieldatei – das ist das Spiel selbst. Die Kachel geht automatisch mit. Danach endgültig weg: Zum Spielen bräuchtest du die Datei wieder.",
                                "The game file – this is the game itself. The tile goes with it automatically. Gone for good afterwards: to play you would need the file again.");
    case ART_ABBILD: return T("Das ist kein Rest, sondern dein Spiel: Liegt die Datei in einem Suchordner von ShadowMount, wird beim nächsten Start wieder ein spielbares Spiel daraus. Gelöscht ist sie endgültig weg.",
                              "This is not a leftover but your game: if the file is in a ShadowMount scan folder, it becomes a playable game again on the next start. Once deleted, it is gone for good.");
    case ART_SPIELSTAND: return T("Alle Spielstände dieses Spiels auf der Konsole. Endgültig weg, außer du hast sie gesichert (PS Plus Cloud oder USB).",
                                  "All saved data of this game on the console. Gone for good unless you backed it up (PS Plus cloud or USB).");
    /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026): PS4-Trophäen eines Kontos gehen nur zusammen */
    case ART_TR_FORTSCHRITT: if (f->Ps4TrSpiel)   /* NEU 1.9 (16.12.2026): einzeln - Test auf der .102 */
                                 return T("Welche Trophäen du in diesem PS4-Spiel hast – die einzige Kopie auf der Konsole. PS5 Cleanup nimmt das Spiel auch aus der Liste deiner PS4-Spiele, damit die PS5 die übrigen Trophäen weiter anzeigt. Was mit dem PSN abgeglichen war, bleibt in deinem Konto; ob es zurück auf die Konsole kommt, ist nicht sicher.",
                                          "Which trophies you have in this PS4 game – the only copy on the console. PS5 Cleanup also takes the game off the list of your PS4 games, so that the PS5 keeps showing the other trophies. What was synced with PSN stays in your account; whether it comes back to the console is not certain.");
                             if (f->Ps4TrKonto)
                                 return T("Welche Trophäen du in diesem PS4-Spiel hast – die einzige Kopie auf der Konsole. Geht nur zusammen mit allen PS4-Trophäen und dem Gesamtzähler dieses Kontos – sonst zeigt die PS5 die Trophäen nicht mehr an. Was mit dem PSN abgeglichen war, bleibt in deinem Konto; ob es zurück auf die Konsole kommt, ist nicht sicher.",
                                          "Which trophies you have in this PS4 game – the only copy on the console. Goes only together with all PS4 trophies and the trophy totals of this account – otherwise the PS5 no longer shows the trophies. What was synced with PSN stays in your account; whether it comes back to the console is not certain.");
                             return T("Welche Trophäen du in diesem Spiel hast – die einzige Kopie auf der Konsole. Was schon mit dem PSN abgeglichen war, bleibt in deinem Konto; ob es zurück auf die Konsole kommt, ist nicht sicher.",
                                      "Which trophies you have in this game – the only copy on the console. Anything already synced with PSN stays in your account; whether it comes back to the console is not certain.");
    case ART_TR_ZAEHLER: return T("Trophäen-Level, Zähler (Bronze/Silber/Gold) und die Liste deiner PS4-Spiele. Geht nur zusammen mit dem Fortschritt aller PS4-Spiele dieses Kontos – sonst zeigt die PS5 die Trophäen nicht mehr an. Beim nächsten PS4-Spiel legt sie beides neu an.",
                                  "Trophy level, totals (bronze/silver/gold) and the list of your PS4 games. Goes only together with the progress of all PS4 games of this account – otherwise the PS5 no longer shows the trophies. It creates both again with the next PS4 game.");   /* NEU 1.9: bis 1.8 "Dein Fortschritt je Spiel bleibt" - ohne ihn lädt die Übersicht nicht */
    case ART_REST:
        if (beg(f->TextBasis, "Trophäen-Statistik ohne Fortschritt", "Trophy statistics without progress"))   /* da_Chris86 30.12.2026 18:13: "was ist Trophäenstatistik ohne Fortschritt? ... Der User wird sich auch das fragen" */
            return T("Neben den Trophäen führt die PS5 für jedes Spiel und jedes Konto eine kleine Statistik-Datei. Diese hier gehören zu Spielen, die nicht mehr installiert sind und von denen dieses Konto keine Trophäen mehr hat. Sie sind Reste – nichts geht verloren.",
                     "Next to the trophies, the PS5 keeps a small statistics file for each game and each account. These belong to games that are no longer installed and of which this account no longer has any trophies. They are leftovers – nothing is lost.");
        return "";
    case ART_TR_LISTE_REST:   /* E-3012-04 (da_Chris86 30.12.2026 17:28: "die sind keinem Konto zugeordnet") - mit Fortschritt hat sie einen SperrGrund (lauf.c) */
        if (f->SperrGrund || f->TrFortschritt) return "";
        return T("Nur die Namen und Bilder der Trophäen. Die PS5 speichert so eine Liste einmal für die ganze Konsole, sie gehört keinem Konto. Das Spiel ist nicht mehr da, und bei keinem Konto auf dieser PS5 wurde Fortschritt darin gefunden – sie ist ein Rest.",
                 "Only the names and images of the trophies. The PS5 stores such a list once for the whole console; it belongs to no account. The game is gone, and no progress in it was found for any account on this PS5 – it is a leftover.");
    case ART_TR_LISTE: return T("Nur Namen und Bilder der Trophäen, nicht dein Fortschritt. Die PS5 legt sie beim Spielstart an; bei selbst kopierten (gedumpten) Spielen klappt das eventuell nicht.",
                                "Only names and images of the trophies, not your progress. The PS5 creates them when the game starts; with self-copied (dumped) games this may not work.");
    case ART_AUFNAHMEN:
        if (f->AufnRest) return T("Begleitdateien und Vorschaubilder, zu denen es keine Aufnahme mehr gibt. Die PS5 zeigt sie nirgends an – es geht nichts verloren.",
                                  "Companion files and thumbnails whose capture no longer exists. The PS5 shows them nowhere – nothing is lost.");   /* NEU 2.0 (B5/B10) */
        if (f->AufnSpiel) {   /* NEU 2.0 (B5/B10): eine einzelne Aufnahme; an einer Trophäe bleibt die Trophäe (da_Chris86 25.12.2026) */
            if (f->AufnTrophae) return f->AufnVideo
                ? T("Dieses Video hängt an einer Trophäe: Die Trophäe bleibt, nur das Video an ihr verschwindet. Endgültig weg, außer du hast es auf PC, Handy oder USB gesichert.",
                    "This video belongs to a trophy: the trophy stays, only the video on it disappears. Gone for good unless you saved it to PC, phone or USB.")
                : T("Dieser Screenshot hängt an einer Trophäe: Die Trophäe bleibt, nur das Bild an ihr verschwindet. Endgültig weg, außer du hast ihn auf PC, Handy oder USB gesichert.",
                    "This screenshot belongs to a trophy: the trophy stays, only the picture on it disappears. Gone for good unless you saved it to PC, phone or USB.");
            return f->AufnVideo ? T("Dieses Video samt Vorschaubild. Endgültig weg, außer du hast es auf PC, Handy oder USB gesichert.",
                                    "This video with its thumbnail. Gone for good unless you saved it to PC, phone or USB.")
                                : T("Dieser Screenshot samt Vorschaubild. Endgültig weg, außer du hast ihn auf PC, Handy oder USB gesichert.",
                                    "This screenshot with its thumbnail. Gone for good unless you saved it to PC, phone or USB.");
        }
        return aufnahmen_systemmenue(f)
        ? T("Alle Screenshots und Videos aus dem Systemmenü der PS5 (außerhalb eines Spiels aufgenommen) samt Vorschaubildern. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
            "All screenshots and videos from the PS5 system menu (taken outside a game) with thumbnails. Gone for good unless you saved them to PC, phone or USB.")
        : T("Alle Screenshots und Videos dieses Spiels samt Vorschaubildern. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
            "All screenshots and videos of this game with thumbnails. Gone for good unless you saved them to PC, phone or USB.");
    case ART_AUFNAHME_UNFERTIG: return T("Das Speichern wurde abgebrochen. Normale Player können solche Videos nicht abspielen; retten ginge höchstens mit Spezialprogrammen.",
                                         "Saving was interrupted. Normal players cannot play such videos; rescuing would only be possible with special tools.");
    case ART_TOOL_DATEN:
        if (f->RestZerlegt)   /* Prüfung 681 (A-1a): der Rest ist nicht geprüft "ohne Inhalt" - er hält, was keinem Ding eindeutig gehört */
            return T("Einstellungen, Listen und Protokolle des Tools, dazu alles, was keinem der einzeln aufgeführten Dinge eindeutig gehört. Das Tool legt den Ordner beim nächsten Start neu an, mit Grundeinstellungen.",
                     "Settings, lists and logs of the tool, plus everything that clearly belongs to none of the separately listed items. The tool recreates the folder on its next start, with default settings.");
        if (f->WichtigLeer)   /* NEU 1.0.8 (Befund 2) */
            return T("Einstellungen des Tools. Geprüft: Darin liegt keine Datei mit Inhalt – es geht also nichts Eigenes verloren. Das Tool legt den Ordner beim nächsten Start neu an.",
                     "Settings of the tool. Checked: there is no file with content in it – so nothing of your own is lost. The tool recreates the folder on its next start.");
        return T("Einstellungen, Listen und Protokolle des Tools. Das Tool legt den Ordner beim nächsten Start neu an, mit Grundeinstellungen.",
                 "Settings, lists and logs of the tool. The tool recreates the folder on its next start, with default settings.");
    case ART_TOOL_DATEN_WICHTIG: {
        if (f->DbKopie)   /* NEU 2.0 (E-3012-03) */
            return T("Eine Kopie von Sonys App-Datenbank, also der Liste deiner Spiele und Apps. Programme legen so eine Kopie an, bevor sie an der Datenbank etwas ändern. Der Haken auf den Block lässt sie aus. Sonys Datenbank selbst bleibt unberührt. Gelöscht ist die Kopie endgültig weg.",
                     "A copy of Sony's app database, the list of your games and apps. Programs make such a copy before they change the database. Ticking the block leaves it out. Sony's database itself is not touched. Once deleted, the copy is gone for good.");
        arena *b = arena_neu();
        const char *dn = daten_ordner(b, f), *w = wichtig_von(f, dn);
        const char *fund = (f->WichtigFund && (!dn || !wichtig_was(dn))) ? VERB(a, T(" (gefunden: ", " (found: "), f->WichtigFund, ")") : "";
        const char *ende = T(" – die sind danach endgültig weg. Die Einstellungen des Tools legt es beim nächsten Start neu an.", " - they are gone for good afterwards. The tool recreates its settings on its next start.");
        if (f->WichtigEigen) { const char *pk = strchr(ende, '.'); if (pk) ende = a_kopie_n(a, ende, (size_t)(pk + 1 - ende)); }   /* Prüfung 825 P3-3: kein Programm bekannt - dann gibt es auch keine Einstellungen eines Tools */
        const char *r = VERB(a, T("Achtung: Hier liegen ", "Warning: this holds "), w ? a_kopie(a, w) : T("eigene Sicherungen", "own backups"), fund, ende);
        arena_frei(b);
        return r;
    }
    case ART_DATEI:
        if (kern_selbst_hochgeladen(f) && f->AblageVon)   /* NEU 1.8 */
            return T("Dieselbe Programmdatei liegt auch im Ordner der App – es ist eine Kopie ihres Programms. Ob die App sie hier abgelegt hat oder du sie hochgeladen hast, lässt sich nicht unterscheiden. Der Haken auf den Block nimmt sie nicht mit – einzeln anhaken geht.",
                     "The same program file is also in the app's folder – it is a copy of its program. Whether the app placed it here or you uploaded it cannot be told apart. Ticking the block does not include it – you can tick it individually.");
        if (kern_selbst_hochgeladen(f))   /* NEU 1.0.10 (13.11.2026) */
            return T("Du hast diese Datei selbst hochgeladen – PS5 Cleanup weiß nicht, ob du sie noch woanders hast. Willst du das Programm später wieder, musst du es neu laden. Der Haken auf den Block nimmt sie nicht mit – einzeln anhaken geht.",
                     "You uploaded this file yourself – PS5 Cleanup cannot know whether you still have it somewhere else. If you want the program back later, you have to get it again. Ticking the block does not include it – you can tick it individually.");
        return "";
    case ART_FAKE_LIZENZ: return T("Die Lizenz eines selbst installierten Spiels, das nicht mehr da ist. Installierst du es neu, bringt das Paket sie wieder mit. Sie gilt auch für die Zusatzinhalte dieses Spiels. Echte Lizenzen fasst PS5 Cleanup nie an.",
                                   "The license of a self-installed game that is no longer there. If you reinstall it, the package brings it back. It also covers this game's add-ons. PS5 Cleanup never touches real licenses.");
    case ART_UNBEKANNT:   /* NEU 1.0.10 (da_Chris86 11.11.2026): universelle Erkennung */
        if (!rest_ungenannt(f)) return "";
        return T("Kein Programm auf deiner PS5, das PS5 Cleanup lesen kann, nennt diesen Ordner – meist stammt er von einer App oder einem Payload, die nicht mehr da sind. Nicht lesbar sind Apps aus PKG-Paketen und Programme, die du von Disc, PC oder Stick lädst: Gehört der Ordner zu so einem, lass ihn stehen.",
                 "No program on your PS5 that PS5 Cleanup can read names this folder – it usually comes from an app or payload that is gone. Not readable are apps from PKG packages and programs you load from disc, PC or USB stick: if the folder belongs to one of those, keep it.");
    case ART_APP_DATEN: return T("Daten, die eine App nachgeladen hat – die App selbst ist weg. Was genau darin steckt, weiß nur die App.",
                                 "Data an app downloaded – the app itself is gone. Only the app knows exactly what is in it.");
    case ART_ALTE_SICHERUNG:
        if (f->ToolKachel)   /* NEU 1.0.10 (13.11.2026): Sicherung von Sonys App-Datenbank unter der Kachel ihres Programms */
            return T("Eine Kopie von Sonys App-Datenbank, die dieses Programm vor seinen eigenen Änderungen angelegt hat. Ohne das Programm wird sie nicht mehr gebraucht. Der Haken auf den Block lässt sie aus – sie geht nur einzeln oder mit „Alles bereinigen“. Sonys Datenbank selbst bleibt unberührt. Gelöscht ist die Kopie endgültig weg.",
                     "A copy of Sony's app database that this program made before its own changes. Without the program it is no longer needed. Ticking the block leaves it out – it only goes individually or with \"Clean up everything\". Sony's database itself is not touched. Once deleted, the copy is gone for good.");
        return T("Kopien der Kachel-Datenbank, die ältere Versionen von PS5 Cleanup vor dem Löschen angelegt haben. Die jetzige Version legt keine mehr an und braucht sie nicht. Gelöscht sind sie endgültig weg.",
                                      "Copies of the tile database that older versions of PS5 Cleanup made before deleting. The current version no longer makes or needs them. Once deleted, they are gone for good.");
    case ART_SPIEL_SICHERUNG: return T("Die Originale deiner Spiele, die der LZ4-Game-Compressor vor dem Packen gesichert hat. Danach endgültig weg.",
                                       "The originals of your games that LZ4-Game-Compressor backed up before packing. Gone for good afterwards.");
    case ART_JAILBREAK:
        /* NEU 1.3: die Ordner von WK Store (Quellcode X-F1REBALL-X/wk-store: src/ps5_launcher.c, store/appcache_clean.c, store/store_remap.c) */
        if (wkstore_teil(f) == 1) return T("Programme von WK Store für Neustart, Ausschalten und Ruhemodus, dazu seine Kopie des Browser-Zwischenspeichers. Der Jailbreak-Start selbst steckt in der PS-Store-Kachel – die fasst PS5 Cleanup nie an.",
                                           "WK Store's programs for restart, power off and rest mode, plus its copy of the browser cache. The jailbreak start itself is in the PS Store tile – PS5 Cleanup never touches that.");
        if (wkstore_teil(f) == 3) return T("Das Programm, das WK Store einrichtet: Es stellt die PS-Store-Kachel um. Du hast es selbst in den Payload-Verwalter hochgeladen. Der eingerichtete Jailbreak-Start läuft auch ohne diese Datei weiter – zum erneuten Einrichten müsstest du sie neu hochladen.",
                                           "The program that sets WK Store up: it changes the PS Store tile. You uploaded it to the payload manager yourself. The jailbreak start that is already set up keeps working without this file – to set it up again you would have to upload it again.");
        if (wkstore_teil(f) == 4) return T("Das Programm, das WK Store wieder entfernt und die PS-Store-Kachel zurückstellt. Du hast es selbst in den Payload-Verwalter hochgeladen. Ohne es lässt sich WK Store nicht zurückbauen – du müsstest es neu hochladen.",
                                           "The program that removes WK Store again and puts the PS Store tile back. You uploaded it to the payload manager yourself. Without it WK Store cannot be removed – you would have to upload it again.");
        if (wkstore_teil(f) == 2) return T("Kopie von Sonys App-Datenbank, die WK Store vor dem Umbau der PS-Store-Kachel angelegt hat. Seine Restore-Datei stellt die Kachel damit zurück. Gelöscht ist die Kopie endgültig weg.",
                                           "Copy of Sony's app database that WK Store made before changing the PS Store tile. Its restore file uses it to put the tile back. Once deleted, the copy is gone for good.");
        return T("Darüber startet dein Jailbreak. Danach startet er über diesen Weg nicht mehr – du musst ihn neu einrichten, mit PC und der passenden App-Version.",
                                 "Your jailbreak starts through this. Afterwards it no longer starts this way – you have to set it up again, with a PC and the matching app version.");
    case ART_USB_KOPIE:   /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53, da_Chris86s USB-Laufwerk: PS5/CREATE stand als "neu herunterladen" da) */
        if (f->UsbKopie == USB_KOPIE_WINDOWS)   /* NEU 1.5 (Muxi 03.12.2026) */
            return T("Diesen Ordner legt Windows an, wenn es ein Laufwerk prüft und repariert. Darin liegen gerettete Bruchstücke von Dateien, meist nicht mehr zu gebrauchen. Mit der Konsole hat er nichts zu tun. Gelöscht ist er endgültig weg.",
                     "Windows creates this folder when it checks and repairs a drive. It holds rescued fragments of files, usually no longer usable. It has nothing to do with the console. Once deleted, it is gone for good.");
        return VERB(a, T("Diesen Ordner legt die PlayStation an, wenn du etwas auf ein USB-Laufwerk kopierst. Darin: deine ", "The PlayStation creates this folder when you copy something to a USB drive. It holds your "),
                    usb_kopie_was(a, f), T(". Gelöscht ist das endgültig weg, außer es liegt noch auf der Konsole oder woanders.", ". Once deleted, it is gone for good unless it is still on the console or somewhere else."));
    case ART_PROTOKOLL:   /* NEU 1.0.8 (07.11.2026) */
        return T("Ein Protokoll von PS5 Cleanup aus einem früheren Lauf. Das Programm braucht es nicht mehr. Gelöscht ist es weg – brauchst du es noch, um einen Fehler zu melden, lass es stehen.",
                 "A log of PS5 Cleanup from an earlier run. The program does not need it anymore. Once deleted, it is gone – if you still need it to report a problem, keep it.");
    case ART_PAKET_DATEI: {   /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12) */
        if (!f->PkgArt) return "";
        const char *n = f->PkgAnzahl > 1 ? a_fmt(a, T("Das sind %d PKG-Dateien auf diesem Speicher. ", "These are %d PKG files on this storage. "), f->PkgAnzahl) : "";
        if (f->ToolKachel) {
            const char *sp = kern_name(a, f->ToolKachel);
            const char *was = f->PkgArt == PKG_UPDATE ? T("Update-Datei", "update file") : f->PkgArt == PKG_DLC ? T("Zusatzinhalt-Datei", "add-on file") : T("Installationsdatei", "install file");
            if (!f->PkgId)   /* NEU 1.0.8 (PS5-Test 07.11.2026): Nummer nicht lesbar - sie steht nur wegen ihres Ordners hier (kachel_bloecke) */
                return VERB(a, n, T("Eine Installationsdatei (PKG) im Ordner von ", "An install file (PKG) in the folder of "), sp,
                            T(". Was genau darin steckt, ließ sich nicht lesen. Was installiert ist, bleibt – gelöscht ist die Datei endgültig weg.",
                              ". What exactly it contains could not be read. What is installed stays – once deleted, the file is gone for good."));
            if (f->PkgSpielFehlt) {   /* NEU 1.0.8 (PS5-Test 07.11.2026): davon ist nur ein Rest da - die Datei ist das Einzige zum Neuinstallieren */
                if (f->PkgAnzahl > 1)
                    return VERB(a, n, T("Von ", "Only leftovers of "), sp,
                                T(" ist gerade nur ein Rest installiert (Kachel ohne Daten). Zum Neuinstallieren bräuchtest du diese Dateien – gelöscht sind sie endgültig weg.",
                                  " are installed right now (a tile without data). To reinstall you would need these files – once deleted, they are gone for good."));
                return VERB(a, T("Eine ", "An "), was, T(" von ", " of "), sp, ". ",
                            T("Installiert ist davon gerade nur ein Rest (Kachel ohne Daten). Zum Neuinstallieren bräuchtest du diese Datei – gelöscht ist sie endgültig weg.",
                              "Only leftovers of it are installed right now (a tile without data). To reinstall you would need this file – once deleted, it is gone for good."));
            }
            return VERB(a, n, f->PkgAnzahl > 1 ? "" : VERB(a, T("Eine ", "An "), was, T(" von ", " of "), sp, ". "),
                        T("Was installiert ist, bleibt – die Datei braucht nur, wer neu installieren will. Gelöscht ist sie endgültig weg.",
                          "What is installed stays – the file is only needed to reinstall. Once deleted, it is gone for good."));
        }
        /* NEU 1.5 (Codex-Prüfung 598, P3): steht im Block eines Programms (pkg_zum_programm, pkg_im_ordner) - Titel ist gelesen */
        if (f->Begleit && !f->Begleit->PkgArt && f->PkgTitel && f->PkgTitel[0])
            return VERB(a, n, T("Eine Installationsdatei (PKG) von ", "An install file (PKG) of "), f->PkgTitel,
                        T(". Sie gehört zu diesem Programm. Gelöscht ist sie endgültig weg – zum Installieren bräuchtest du sie wieder.",
                          ". It belongs to this program. Once deleted, it is gone for good – to install you would need it again."));
        const eintrag *kk = f->PkgOhneSpiel ? f : f->Begleit;
        if (kk && kk->PkgOhneSpiel)
            return VERB(a, n, T("Dieses Spiel ist gerade nicht installiert. Seine PKG-Dateien sind alles, was davon auf der Konsole liegt – gelöscht ist es ganz weg von der Konsole. Zum Spielen bräuchtest du die Dateien wieder.",
                                "This game is not installed right now. Its PKG files are all there is of it on the console – once deleted, it is gone from the console completely. To play you would need the files again."));
        return VERB(a, n, T("Eine Installationsdatei (PKG). Zu welchem Spiel sie gehört, ließ sich nicht lesen. Gelöscht ist sie endgültig weg – zum Installieren bräuchtest du sie wieder.",
                            "An install file (PKG). Which game it belongs to could not be read. Once deleted, it is gone for good – to install you would need it again."));
    }
    default: return "";
    }
    return "";
}

/* Update/Zusatzinhalt eines noch installierten Spiels (da_Chris86 31.10.2026 12:49: "wenn ein Spiel gelöscht wird, dann alles samt Inhalt") */
bool kern_nur_mit_spiel(kern *k, const eintrag *f)
{
    if (f->MitApp == 2 && f->ToolKachel) return true;   /* NEU 1.3: ps4mount-Daten eines installierten Spiels */
    if (!f->Teil || !strcmp(f->Teil, "Spiel") || !f->Gruppe) return false;
    FUER_ALLE(s) if (s != f && ist_teil(s, "Spiel") && s->Gruppe && txt_gleich_ci(s->Gruppe, f->Gruppe)) return true;
    return false;
}

/* "Danach endgültig weg: 12 Spielstände, 3 Spieldateien, ..." - nur was gewählt UND rot ist */
const char *kern_endgueltig_satz(kern *k, arena *a)
{
    int smz = 0, spst = 0, datei = 0, trf = 0, trd = 0, aufn = 0, aufn_sys = 0, gal = 0, sich = 0, jb = 0, pkg = 0, kopie = 0, fass = 0, imp = 0; bool pld = false;
    sliste wichtig = {0}, aufn_ids = {0};
    FUER_ALLE(f) {
        if (!f->Wahl || f->Gesperrt) continue;
        if (sm_zusatz(f)) smz++;   /* NEU 1.5 (Muxi) */
        if (f->KrakenId) { datei++; continue; }   /* Prüfung 823 P2-2: rot, fehlte aber im Satz */
        if (playden_daten(f) && !(f->ToolKachel && f->ToolKachel->Wahl)) pld = true;   /* Prüfung 823 P3-1 */
        switch (f->Art) {
        case ART_PAKET_DATEI: pkg += f->PkgAnzahl > 0 ? f->PkgAnzahl : 1; break;   /* NEU 1.0.8 (Befund 12) */
        case ART_SPIELSTAND: spst++; break;
        case ART_SM_DATEI: case ART_ABBILD: if (!playden_starter(f)) datei++; break;   /* F-136: der Starter eines Playden-Spiels ist gelb - Playden legt ihn neu an */
        case ART_TR_FORTSCHRITT: trf++; break;
        case ART_TR_DATEN: trd++; break;
        case ART_AUFNAHMEN: {
            /* NEU 2.0 (B5/B10): Aufnahmen stehen einzeln - gezählt wird je Spiel, nicht je Aufnahme (Gesamttest 26.12.: "5 Spiele mit
             * Aufnahmen" bei 2 Spielen); "Reste ohne Aufnahme" gehen nicht verloren und zählen nicht */
            if (f->AufnRest) break;
            if (f->AufnSpiel) {
                bool da = false;
                for (int i = 0; i < aufn_ids.n && !da; i++) da = !strcmp(aufn_ids.e[i], f->AufnSpiel);
                if (da) break;
                sl_add(a, &aufn_ids, f->AufnSpiel);
            }
            if (aufnahmen_systemmenue(f)) aufn_sys++; else aufn++;   /* NEU 1.5: Systemmenü ist kein Spiel */
            break;
        }
        case ART_GALERIE_SONST: gal++; break;
        case ART_USB_KOPIE: kopie++; break;   /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53) */
        case ART_STORE_FASSUNG: fass++; break;   /* NEU 1.0.9 (#145) */
        case ART_SPIEL_SICHERUNG: if (f->PlImport) imp++; else sich++; break;
        case ART_JAILBREAK: jb++; break;
        case ART_TOOL_DATEN_WICHTIG: {
            if (f->PlSpst || playden_spielstand(ohne_ort(f))) { spst++; break; }   /* NEU 2.1 (F-139): Spielstände eines Playden-Spiels standen nicht im Satz */
            const bool db = f->DbKopie || kern_db_sicherung(f);   /* Prüfung 823 P2-4 */
            const char *dn = f->DbKopie ? f->DbKopie : daten_ordner(a, f), *w = db ? T("Sicherung von Sonys App-Datenbank", "backup of Sony's app database") : wichtig_von(f, dn);
            if (!dn && w && f->PfadeBasis.n > 0) dn = r_r(a, f->WichtigPfad ? f->WichtigPfad : f->PfadeBasis.e[0], "^(/mnt/(usb|ext)\\d+|/user/data(/homebrew)?)/", "");   /* Prüfung 822 P3-3: wie die Zeile, "fbneo/games" */   /* NEU 2.1 (F-139): Ordner auf USB und M.2, unter homebrew */
            if (dn && w) {   /* NEU 1.9 (PS5-Test 14.12.2026): ein zerlegter Datenordner (PC Game Launcher) nannte denselben Satz je Teil - nur einmal */
                const char *z = VERB(a, mit_deine(a, w), " (", dn, ")"); bool da = false;
                for (int i = 0; i < wichtig.n && !da; i++) da = !strcmp(wichtig.e[i], z);
                if (!da) sl_add(a, &wichtig, z);
            }
            break;
        }
        default:
            if (f->PkgOffen && f->PfadeBasis.n > 0) {   /* Prüfung 823 P2-1: nicht ganz durchsucht - rot, fehlte aber im Satz */
                const char *z = VERB(a, T("vermutlich eigene Spiele, Spielstände oder Sicherungen", "probably own games, saves or backups"), " (", h_blatt(a, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0]), ")"); bool da = false;
                for (int i = 0; i < wichtig.n && !da; i++) da = !strcmp(wichtig.e[i], z);
                if (!da) sl_add(a, &wichtig, z);
            }
            break;
        }
        /* ShadowMount: Spiel + Kachel (vollständige Bereinigung, Speicher wird geleert) zählt als Spieldatei */
        if (f->Art == ART_SM_KACHEL && f->Quelle[0]) for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], f->Quelle)) {
            bool zeile = false; FUER_ALLE(d) if (d->SmDatei && d->SmKachel == f && d->Wahl) zeile = true;
            if (!zeile) datei++;
            break;
        }
    }
    sliste t = {0};
    /* 1.5: T() direkt im Aufruf (vorher im Makro aus Parametern - das Wörterbuch fand die Texte nicht, in es/pt stand Englisch) */
    #define TEIL(n, t1, tN) if (n > 0) sl_add(a, &t, VERB(a, a_fmt(a, "%d", n), " ", n == 1 ? (t1) : (tN)))
    TEIL(smz, T("Update/Zusatzinhalte eines ShadowMount-Spiels", "update/add-ons of a ShadowMount game"), T("Updates/Zusatzinhalte von ShadowMount-Spielen", "updates/add-ons of ShadowMount games"));   /* NEU 1.5 (Muxi) */
    TEIL(spst, T("Spielstand (Spiel)", "saved-data set"), T("Spielstände (Spiele)", "saved-data sets"));
    TEIL(datei, T("Spieldatei", "game file"), T("Spieldateien", "game files"));
    TEIL(trf, T("Trophäen-Fortschritt", "trophy progress"), T("Trophäen-Fortschritte", "trophy progress entries"));
    TEIL(trd, T("Trophäen-Datei", "trophy data item"), T("Trophäen-Dateien", "trophy data items"));
    TEIL(aufn, T("Spiel mit Aufnahmen", "game with captures"), T("Spiele mit Aufnahmen", "games with captures"));
    TEIL(aufn_sys, T("Eintrag mit Aufnahmen aus dem Systemmenü", "entry with captures from the system menu"), T("Einträge mit Aufnahmen aus dem Systemmenü", "entries with captures from the system menu"));   /* NEU 1.5 */
    TEIL(gal, T("Galerie-Eintrag", "gallery item"), T("Galerie-Einträge", "gallery items"));
    TEIL(pkg, T("Installationsdatei (PKG)", "install file (PKG)"), T("Installationsdateien (PKG)", "install files (PKG)"));
    TEIL(kopie, T("Ordner mit deinen Daten auf dem USB-Laufwerk", "folder with your data on the USB drive"), T("Ordner mit deinen Daten auf dem USB-Laufwerk", "folders with your data on the USB drive"));
    TEIL(imp, T("importiertes Playden-Spiel", "imported Playden game"), T("importierte Playden-Spiele", "imported Playden games"));   /* NEU 2.1 (F-135) */
    TEIL(fass, T("ältere Fassung einer App (ProsperoStore)", "older version of an app (ProsperoStore)"), T("ältere Fassungen von Apps (ProsperoStore)", "older versions of apps (ProsperoStore)"));   /* NEU 1.0.9 (#145) */
    #undef TEIL
    if (sich > 0) sl_add(a, &t, T("deine Spiel-Sicherungen (LZ4-Game-Compressor)", "your game backups (LZ4-Game-Compressor)"));
    for (int i = 0; i < wichtig.n && (i < 8 || wichtig.n == 9); i++) sl_add(a, &t, wichtig.e[i]);
    if (wichtig.n > 9) { const char *m = a_fmt(a, T("… und %d weitere", "… and %d more"), wichtig.n - 8); t.e[t.n - 1] = VERB(a, t.e[t.n - 1], " ", m); }   /* Prüfung 822: nicht beliebig lang */
    const char *s = t.n ? VERB(a, T("Danach endgültig weg: ", "Gone for good afterwards: "), sl_join(a, &t, ", "), ".") : "";
    if (pld) s = VERB(a, s, s[0] ? " " : "", T("Playden startet danach nicht mehr", "Playden no longer starts afterwards"), ".");   /* Prüfung 823 P3-1 */
    if (jb > 0) s = VERB(a, s, s[0] ? " " : "", T("Dein Jailbreak muss danach neu eingerichtet werden.", "Your jailbreak has to be set up again afterwards."));
    return s;
}
