/* PS5 Cleanup - Geisterkacheln: welche Kachel bekommt welche Behandlung - siehe kern.h "GEIST_*"
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * da_Chris86 31.10.2026 21:50 (Punkt 4): Einbindungen lösen und mehrere Deinstallationsversuche nur für nachweislich
 * unterstützte Anwendungen; bei unklarer Zuordnung bleibt die Anwendung unverändert; ShadowMount+ auf FW 12.00 beachten.
 * Belegt ist nur ps5upload: register.c (unregister_title) löst die eigene nullfs-Einbindung /data/ps5upload/tile/PSUP00001 ->
 * /system_ex/app/PSUP00001, deinstalliert über Sony und versucht es bis zu zweimal erneut (webui_tile.c:180: auf FW 13.x
 * entfernt eine Deinstallation nur einen von zwei Einträgen). ShadowMount+-Kacheln: im echten Test (FW 12.00, 31.10.2026)
 * verschwanden sie nach dem Anhalten von ShadowMount+ mit EINEM Sony-Auftrag - eine noch bestehende Einbindung bedeutet,
 * dass ShadowMount+ oder kstuff wieder eingebunden hat: dann unverändert lassen.
 * NEU 1.0.7 (da_Chris86 01.11.2026 23:19 "ja soll schon weg", PS5-Test 23:13): kstuff hängt Spiele, die als ORDNER auf der M.2 liegen,
 * sofort wieder ein, sobald ShadowMount+ angehalten ist (klog: "Title Mounted Successfully: <Ordner> -> /system_ex/app/<ID>"). Zeigt die
 * nullfs-Einbindung genau auf den Spielordner, den die Kachel selbst nennt, gehört sie nachweislich zu dieser Kachel (GEIST_EIGENES_SPIEL).
 * Reine Entscheidung - liest und verändert nichts.
 */
#include "kern.h"
#include <string.h>
#include <stdio.h>

/* NEU 1.4 (PS5-Test da_Chris86 28.11.2026, Rückmeldung #260 - "es soll löschen", Entscheidung 27.11.): Kraken Mount bindet ein Spiel aus
 * seinem eigenen Einhängeort /mnt/krakenmount/<Spiel> per nullfs auf /system_ex/app/<Kennung> ein. Ist Kraken Mount in diesem Lauf wie alle
 * nachgeladenen Hilfsprogramme sauber beendet (hinterlassen_ok), gehört die Einbindung keinem mehr - sie wird wie jede hinterlassene gelöst,
 * danach geht die Kachel. Die Spieldatei bleibt (sie liegt nicht hier, /mnt/krakenmount ist nur Kraken Mounts Einhängeort). */
static bool kraken_quelle(const char *q)
{
    if (!q || strncmp(q, "/mnt/krakenmount/", 17) || !q[17] || q[17] == '/') return false;
    return !strstr(q, "//") && !strstr(q, "/./") && !strstr(q, "/../") && !strchr(q, '\n') && !(strlen(q) >= 3 && !strcmp(q + strlen(q) - 3, "/.."));
}
/* NEU 1.4 (PS5-Test da_Chris86 29.11.2026, FPS-Monitor-Panel FPSM00001: nullfs /data/fps-monitor/tile/FPSM00001 -> /system_ex/app/FPSM00001,
 * ein anderes Hilfsprogramm ließ sich nicht beenden - die Kachel blieb "Zuordnung unklar"): derselbe Aufbau wie ps5upload. Ein Programm legt
 * seine Kachel aus dem eigenen Ordner /data/<Programm>/tile/<Kennung> an und bindet ihn ein. Endet die Quelle genau auf "/tile/<Kennung DIESER
 * Kachel>" direkt unter einem Daten-Ordner, gehört die Einbindung nachweislich zu dieser Kachel - Behandlung wie ps5upload (lösen, bis zu drei
 * Aufträge). Der Ordner selbst bleibt (Daten des Programms). Keine ungewöhnliche Schreibweise, genau eine Ebene unter /data. */
static bool eigene_kachel_quelle(const char *id, const char *q)
{
    if (!id || strlen(id) != 9 || !q) return false;
    if (!strncmp(q, "/user/data/", 11)) q += 5;
    if (strncmp(q, "/data/", 6) || strchr(q, '\n') || strstr(q, "//")) return false;
    size_t l = strlen(q);
    while (l > 1 && q[l - 1] == '/') l--;
    if (l <= 6) return false;   /* Codex-Prüfung 578 (P2): nur "/data/" - nichts dahinter */
    const char *n = q + 6, *s = memchr(n, '/', l - 6);
    if (!s || s == n || (s - n == 1 && n[0] == '.') || (s - n == 2 && n[0] == '.' && n[1] == '.')) return false;
    char soll[32]; snprintf(soll, sizeof soll, "/tile/%s", id);
    size_t rest = l - (size_t)(s - q);
    return rest == strlen(soll) && !strncmp(s, soll, rest);
}
/* NEU 1.0.7: ein Spielordner an einem Ort, den ShadowMount+/kstuff durchsuchen - nie Systemordner, keine ungewöhnliche Schreibweise */
static bool spielordner_ok(const char *q)
{
    if (!q || !q[0] || strstr(q, "//") || strstr(q, "/./") || strstr(q, "/../") || strchr(q, '\n')) return false;
    size_t l = strlen(q);
    if (l >= 3 && !strcmp(q + l - 3, "/..")) return false;
    static const char *const ORTE[] = { "/mnt/ext0/", "/mnt/ext1/", "/data/", "/user/data/", NULL };
    for (int i = 0; ORTE[i]; i++) if (!strncmp(q, ORTE[i], strlen(ORTE[i])) && q[strlen(ORTE[i])] && q[strlen(ORTE[i])] != '/') return true;
    if (!strncmp(q, "/mnt/usb", 8) && q[8] >= '0' && q[8] <= '9') { const char *s = strchr(q + 8, '/'); return s && s[1] && s[1] != '/'; }
    return false;
}
static const char *ohne_user(const char *p) { return !strncmp(p, "/user/data/", 11) ? p + 5 : p; }   /* "/user/data/x" = "/data/x" */
static bool gleiche_quelle(const char *a, const char *b)
{
    if (!a || !b) return false;
    a = ohne_user(a); b = ohne_user(b);
    size_t la = strlen(a), lb = strlen(b);
    while (la > 1 && a[la - 1] == '/') la--;
    while (lb > 1 && b[lb - 1] == '/') lb--;
    return la > 0 && la == lb && !strncmp(a, b, la);
}

/* NEU 1.0.10 (da_Chris86 14.11.2026 14:28): nur wahr, solange in diesem Löschlauf alle nachgeladenen Hilfsprogramme sauber beendet sind */
static bool hinterlassen_ok = false;
void kern_geist_hinterlassen(bool an) { hinterlassen_ok = an; }

int kern_geist_regel(const char *id, int eingehaengt, const char *fstyp, const char *quelle, const char *eigene_quelle, const char **grund)
{
    *grund = "";
    if (!id || !id[0]) { *grund = T("Kennung fehlt", "ID missing"); return GEIST_UNVERAENDERT; }
    if (eingehaengt == 0) return GEIST_NORMAL;
    if (eingehaengt < 0) { *grund = T("ob dort etwas eingebunden ist, ließ sich nicht feststellen", "whether something is mounted there could not be determined"); return GEIST_UNVERAENDERT; }
    /* NEU 1.6 (Fundament, Codex 610 C): der feste ps5upload-Fall (/data/ps5upload/tile/PSUP00001) ist genau diese allgemeine Regel -
     * eine eigene Liste gibt es nicht mehr. ps5upload bekommt weiter seinen eigenen Grund-Text. */
    if (fstyp && !strcmp(fstyp, "nullfs") && eigene_kachel_quelle(id, quelle)) {   /* NEU 1.4 (FPS-Monitor-Panel, wie ps5upload) */
        if (!strcmp(id, "PSUP00001")) { *grund = T("Einbindung von ps5upload – wird vor Sonys Deinstallation gelöst", "mount of ps5upload – released before Sony's uninstall"); return GEIST_PS5UPLOAD; }
        *grund = T("Einbindung aus dem eigenen Kachel-Ordner des Programms (wie ps5upload) – wird vor Sonys Deinstallation gelöst, der Ordner bleibt",
                   "mount from the program's own tile folder (like ps5upload) – released before Sony's uninstall, the folder stays");
        return GEIST_PS5UPLOAD;
    }
    if (fstyp && !strcmp(fstyp, "nullfs") && spielordner_ok(eigene_quelle) && spielordner_ok(quelle) && gleiche_quelle(quelle, eigene_quelle)) {
        /* NEU 1.3 (20.11.2026, Rückmeldung #70): der eigene Zwischenspeicher eines Spiels im Kraken-Aufbau (Kraken Mount, TITAN CORE:
         * /data/<Programm>/caches/<Kennung>, Stempel .done geprüft) - die Kachel läuft aus ihm; er geht danach mit dem Spiel */
        size_t lq = strlen(eigene_quelle), li = strlen(id);
        if (lq > li + 8 && !strcmp(eigene_quelle + lq - li, id) && !strncmp(eigene_quelle + lq - li - 8, "/caches/", 8)) {
            *grund = T("Einbindung des eigenen Zwischenspeichers (Kraken-Aufbau) – wird vor Sonys Deinstallation gelöst",
                       "mount of the game's own cache (Kraken layout) – released before Sony's uninstall");
            return GEIST_EIGENES_SPIEL;
        }
        *grund = T("Einbindung des eigenen Spielordners (kstuff/ShadowMount) – wird vor Sonys Deinstallation gelöst, der Spielordner bleibt",
                   "mount of the game's own folder (kstuff/ShadowMount) – released before Sony's uninstall, the game folder stays");
        return GEIST_EIGENES_SPIEL;
    }
    if (hinterlassen_ok && fstyp && !strcmp(fstyp, "nullfs") && (spielordner_ok(quelle) || kraken_quelle(quelle))) {
        *grund = T("Einbindung eines beendeten Hilfsprogramms – wird vor Sonys Deinstallation gelöst, Spieldatei und Spielordner bleiben",
                   "mount left by a closed helper program – released before Sony's uninstall, game file and game folder stay");
        return GEIST_HINTERLASSEN;
    }
    /* NEU 1.4 (PS5-Test da_Chris86 28.11.2026, Rückmeldung #260): Kraken Mount bindet aus seinem eigenen Ordner /mnt/krakenmount/<Spiel>
     * ein - dann den wahren Grund nennen und was zu tun ist (vorher "ShadowMount+, kstuff oder unbekannt" und die Bitte ums Protokoll).
     * Nur der Text - der Eintrag bleibt wie bisher unverändert. */
    if (fstyp && !strcmp(fstyp, "nullfs") && quelle && !strncmp(quelle, "/mnt/krakenmount/", 17)) {
        *grund = T("von Kraken Mount eingebunden – bleibt, solange Kraken Mount läuft. Empfehlung: die PS5 neu starten, Kraken Mount nicht laden, dann nochmal löschen",
                   "mounted by Kraken Mount – stays while Kraken Mount is running. Recommended: restart the PS5 without loading Kraken Mount, then delete again");
        return GEIST_UNVERAENDERT;
    }
    /* NEU 2.0 (Rückmeldung #3200): die Quelle liegt in ShadowMounts eigenem Einhängeort - dann den wahren Grund und den Ausweg nennen. Nur der
     * Text - der Eintrag bleibt wie bisher unverändert (das Abbild dahinter ist womöglich noch eingehängt). */
    if (fstyp && !strcmp(fstyp, "nullfs") && quelle && !strncmp(quelle, "/mnt/shadowmnt/", 15)) {
        *grund = T("von ShadowMount+ eingebunden und noch nicht gelöst – darum unverändert. Empfehlung: die PS5 neu starten, ShadowMount nicht laden, dann nochmal löschen",
                   "mounted by ShadowMount+ and not released yet – so left unchanged. Recommended: restart the PS5 without loading ShadowMount, then delete again");
        return GEIST_UNVERAENDERT;
    }
    *grund = T("im Systemordner ist noch etwas eingebunden (ShadowMount+, kstuff oder unbekannt) – Zuordnung unklar, darum unverändert",
               "something is still mounted in the system folder (ShadowMount+, kstuff or unknown) – assignment unclear, so left unchanged");
    return GEIST_UNVERAENDERT;
}
