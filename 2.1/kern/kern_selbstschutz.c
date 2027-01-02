/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_selbstschutz.c - NEU in 1.1 (gibt es in 1.0.5 nicht):
 * PS5 Cleanup darf während einer Bereinigung weder sich selbst noch den
 * seine eigenen Dateien entfernen - egal, wo sie liegen. Ganz zum Schluss entfernt es sich selbst
 * (vollständige Bereinigung: immer; Auswahl: auf Nachfrage) - da_Chris86 28.10.2026. Der Homebrew Launcher
 * gehört nicht dazu und hat keinen Sonderschutz mehr.
 *
 * Grundsatz: Der Selbstschutz kann nur ZUSÄTZLICH sperren. Er wird vor der
 * unveränderten Schutzliste aus 1.0.5 geprüft und erlaubt nie etwas, was
 * 1.0.5 sperrt. Ist er aus (k->SCHUTZ.aktiv == false), verhält sich der Kern
 * exakt wie 1.0.5 (darauf beruhen alle Vergleiche der Schritte 1-5).
 *
 * Geschützt (seit 1.4, #312 - nur noch die festen eigenen Orte): die eigenen Daten /user/data/PS5Cleanup, die App mit Kachel
 * (Ort fest oder laut Kachel, mit unserer Markierung) samt Web-Zwischenspeicher, der Ordner, aus dem das Programm gerade läuft.
 * Bis 1.3 zusätzlich jede ELF-Kopie mit KERN_KENNUNG auf der ganzen Konsole und bei unklarem eigenem Ort alle Homebrew-Daten -
 * beides entfernt (siehe unten).
 */
#define _GNU_SOURCE
#include "kern.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Diese Kennung steckt in jedem Programm, das den Kern enthält - daran wird
 * eine eboot.elf als "PS5 Cleanup" erkannt. */
__attribute__((used)) const char KERN_KENNUNG[] = "PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz";

#define A (k->a)

static void schuetze(kern *k, const char *p) { if (!h_hat(&k->SCHUTZ.pfade, p)) sl_add(A, &k->SCHUTZ.pfade, a_kopie(A, p)); }   /* 1.0.8: Kopie (Pfad kann aus kurzlebigem Speicher stammen) */
/* NEU 28.10.2026 (da_Chris86): gehört zu PS5 Cleanup selbst - während des Laufs geschützt, am Ende entfernbar */
static void eigen(kern *k, const char *p) { schuetze(k, p); if (!h_hat(&k->SCHUTZ.eigene, p)) sl_add(A, &k->SCHUTZ.eigene, a_kopie(A, p)); }

void kern_selbstschutz_eigener_pfad(kern *k, const char *p)
{
    /* NEU 1.0.6 (PS5-Test 29.10.2026 23:45, Kernel-Protokoll): Über die eigene Kachel läuft die Oberfläche als App PSCL00002 -
     * ihr Arbeitsordner ist dann der Laufzeitbereich /mnt/sandbox/PSCL00002_000 (eine Sicht des Systems auf die App, kein
     * Speicherort). Als "eigener Ordner" geführt, scheiterte die Selbstentfernung daran ("SICHERHEITSSTOPP ... ist gesperrt",
     * 1 Fehler -> Kachel und Startordner blieben; ebenso in Schritt 4 um 22:53). Er wird darum nur geschützt, nie gelöscht.
     * Bekannt ist der eigene Ort trotzdem (die eigene App) - wie bisher wird darum nicht "unsicher" gesperrt. */
    if (p && (!strcmp(p, "/mnt/sandbox") || !strncmp(p, "/mnt/sandbox/", 13))) { schuetze(k, p); k->SCHUTZ.eigen_gefunden = true; return; }
    if (p && p[0] == '/') { eigen(k, p); k->SCHUTZ.eigen_gefunden = true; }
}
/* NEU 1.3 (PS5-Test da_Chris86 19.11.2026, Hintergrund-Probe: 69 Einträge "Ort von PS5 Cleanup unklar"): Das Hintergrundprogramm wird
 * vom Payload-Lader direkt in den Arbeitsspeicher geladen - es hat keinen Ordner, aus dem es läuft (Arbeitsordner "/"). Sein Ort ist
 * damit bekannt: Es läuft weiter, auch wenn jede Kopie auf einem Speicher gelöscht wird (Entscheidung 28.10.2026: PS5 Cleanup läuft im
 * Arbeitsspeicher und darf sich selbst mit löschen). (Seit 1.4 werden Kopien nicht mehr gesucht, #312.) */
void kern_selbstschutz_im_speicher(kern *k) { k->SCHUTZ.eigen_gefunden = true; }


/* NEU 1.4 (#312, #211, #320 - da_Chris86 28.11.2026: "wieso sucht PS5 Cleanup überall nach Kopien von sich selbst? Wo sollen sie denn
 * dann sein?", "Solange es nicht die Systemdatei, Lizenzen, Konto, Laufwerk betrifft, soll doch der User löschen können, was er gern
 * möchte"): die Suche nach Kopien von PS5 Cleanup auf der ganzen Konsole (seit 1.1, S2) ist entfernt. Sie sperrte fremde Ordner - einen
 * nicht lesbaren Unterordner (BrowserPS5 "web", PS5X360 "phone-camera", Playden) oder eine dort liegende Kopie - samt der ganzen App,
 * und war der langsamste Teil des Nachschauens (PS5 da_Chris86 16.11.2026: 25 von 33 s). Nötig ist sie nicht mehr: die .elf läuft im
 * Arbeitsspeicher und darf ihre Datei mitlöschen (Entscheidung 28.10.2026); die App liegt an einem festen Ort, den ihre Kachel nennt
 * (mount.lnk - dort suchen auch ShadowMount Plus und Kraken) - der wird unten geschützt. Eine .elf-Kopie steht jetzt wie jede andere Datei
 * in der Liste und ist löschbar. Ob etwas gerade eingebunden ist, prüft die Löschschicht über die Einhängeliste des Systems. */

/* Ort, auf den die Kachel PSCL00001 zeigt (ShadowMounts mount.lnk, wie start/selbstweg.c sw_app_kachel_unser) - /data als /user/data.
 * Nur lesen; jeder Fehler heißt "unbekannt" (NULL). */
static const char *app_ort_aus_kachel(kern *k)
{
    const char *volatile ort = NULL;
    VERSUCHE {
        dliste *l = s_existiert(k->S, "/user/app/PSCL00001") ? s_liste(k->S, "/user/app/PSCL00001", false) : NULL;
        for (int i = 0; l && i < l->n && !ort; i++) {
            const datei *e = &l->e[i];
            if (e->ist_ordner || e->ist_link || strcmp(e->name, "mount.lnk")) continue;
            long long eg = S_GR(k->S, "/user/app/PSCL00001/mount.lnk", e); if (eg < 1 || eg > 255) continue;
            char b[256] = ""; size_t n = 0;
            if (!s_lies_ab(k->S, "/user/app/PSCL00001/mount.lnk", 0, (size_t)eg, (unsigned char *)b, &n) || n == 0 || n > 255) continue;
            b[n] = 0; while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r' || b[n - 1] == 0 || b[n - 1] == '/')) b[--n] = 0;
            if (b[0] != '/' || h_m(b, "//|(^|/)\\.\\.?(/|$)")) continue;
            ort = !strncmp(b, "/data/", 6) ? VERB(A, "/user", b) : a_kopie(A, b);
        }
    } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ort = NULL; } ENDE_VERSUCHE;
    return ort;
}
/* liegt in o unsere Markierung der App (fertig oder Installation begonnen)? */
static bool app_marke(kern *k, const char *o)
{
    volatile bool ja = false;
    VERSUCHE { ja = s_existiert(k->S, VERB(A, o, "/.ps5cleanup_app")) || s_existiert(k->S, VERB(A, o, "/.ps5cleanup_app_neu")); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = false; } ENDE_VERSUCHE;
    return ja;
}

void kern_selbstschutz_ermitteln(kern *k)
{
    k->SUCHE_SCHRITT = 0; k->SUCHE_ORT = -1; k->SUCHE_TEIL = 0;   /* NEU 1.1: Fortschritt der Suche (nur Anzeige) - zuerst die Sicherheitsprüfung */
    kern_privat_neu(k);   /* NEU 1.0.9: private Orte gelten je Suche - hier beginnt sie (die Selbstschutz-Suche liest sie als Erste) */
    k->SCHUTZ.aktiv = true;
    k->SCHUTZ.fehler = NULL;
    k->SCHUTZ.app_teile = (sliste){0};   /* NEU 1.4: je Suche neu */
    k->SCHUTZ.diag = (sliste){0}; k->SCHUTZ.zu_tief = (sliste){0}; k->SCHUTZ.sys_datiert = (sliste){0};   /* NEU 1.0.8 (Codex-Prüfung 71): die Diagnose gilt je Suche */
    k->SCHUTZ.lese_fehler = (sliste){0}; k->SCHUTZ.lese_code = (sliste){0};   /* NEU 1.0.10 */
    k->MESS119 = (schutz_mess){0};   /* NEU 1.4 (#119): Messung je Suche neu (die Suche nach Kopien gibt es seit #312 nicht mehr) */
    /* eigene Daten (Einstellungen, Protokolle) */
    eigen(k, "/user/data/PS5Cleanup");
    /* NEU 1.9 (da_Chris86 19.12.2026 07:47): der Web-Zwischenspeicher der Oberfläche (sie läuft als PSCL00002 aus dem eigenen Startordner;
     * PSCL-Kennungen gelten nie als fremd, kern_art.c) gehört zu PS5 Cleanup - geschützt, geht erst ganz am Ende bzw. beim Deinstallieren */
    eigen(k, "/system_data/httpcache/nobackup/PSCL00002");
    /* NEU 1.0.6: die eigene Startbildschirm-Kachel PSCL00001 (start/kachel.c) - nur, wenn unsere Markierung
     * darin liegt (sonst gehört die Kennung einer anderen App und wird ganz normal behandelt) */
    /* NEU 1.6 (#899, FW 13.60: "PS5 verweigert den Zugriff auf /user/app/PSCL00001 (550) – zur Sicherheit wird abgebrochen", beim zweiten
     * Versuch ging es): lässt sich die Kachel gerade nicht lesen (z. B. weil der Start sie im selben Moment bei Sony neu einträgt), bricht
     * das nicht mehr alles ab - sie wird dann vorsichtshalber nur GESCHÜTZT (nie gelöscht, auch nicht von der Selbstentfernung). */
    /* Codex 612 (P2): der vorsichtshalber gesetzte Schutz eines früheren Nachschauens gilt nicht weiter - sonst bliebe eine fremde App
     * PSCL00001 bis zum Programmende gesperrt. Unsere eigenen Teile (eigene) bleiben. */
    if (k->SCHUTZ.kachel_unklar) {
        static const char *const KT[] = { "/user/app/PSCL00001", "/user/appmeta/PSCL00001", "/system_data/priv/appmeta/PSCL00001", "/system_data/httpcache/nobackup/PSCL00001", NULL };
        for (int t = 0; KT[t]; t++) {
            if (h_hat(&k->SCHUTZ.eigene, KT[t])) continue;
            for (int i = 0; i < k->SCHUTZ.pfade.n; i++) if (!strcmp(k->SCHUTZ.pfade.e[i], KT[t])) { k->SCHUTZ.pfade.e[i] = k->SCHUTZ.pfade.e[--k->SCHUTZ.pfade.n]; break; }
        }
        k->SCHUTZ.kachel_unklar = false;
    }
    volatile int kachel_eigen = 0;   /* 1 unsere, 0 nicht unsere, -1 nicht lesbar */
    VERSUCHE { kachel_eigen = s_existiert(k->S, "/user/app/PSCL00001/.ps5cleanup_kachel") ? 1 : 0; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); kachel_eigen = -1; } ENDE_VERSUCHE;
    if (kachel_eigen == 1) {
        eigen(k, "/user/app/PSCL00001");
        eigen(k, "/user/appmeta/PSCL00001");
        eigen(k, "/system_data/priv/appmeta/PSCL00001");
        eigen(k, "/system_data/httpcache/nobackup/PSCL00001");   /* NEU 1.4: Web-Zwischenspeicher der eigenen Kachel */
    } else if (kachel_eigen < 0) {
        k->SCHUTZ.kachel_unklar = true;
        schuetze(k, "/user/app/PSCL00001");
        schuetze(k, "/user/appmeta/PSCL00001");
        schuetze(k, "/system_data/priv/appmeta/PSCL00001");
        schuetze(k, "/system_data/httpcache/nobackup/PSCL00001");
        kern_melde(k, T("Hinweis: Die Kachel von PS5 Cleanup (/user/app/PSCL00001) ließ sich gerade nicht lesen – sie bleibt vorsichtshalber unverändert.",
                        "Note: PS5 Cleanup's tile (/user/app/PSCL00001) could not be read right now – it stays unchanged to be safe."));
    }
    /* NEU 1.4 (Codex-Prüfung 529, P1): die App mit eigener Kachel (/data/homebrew/PSCL00001). Ihr eboot.bin ist ein SELF (keine ELF mit
     * unserer Kennung) - erkannt wird sie an unserer Markierung (fertig oder Installation begonnen). Dann gehören Ordner und Kachel zu
     * PS5 Cleanup: geschützt beim Löschen, entfernt nur über "PS5 Cleanup deinstallieren" (der Hintergrundteil, mit der Kachel). */
    /* NEU 1.4 (#312, da_Chris86 28.11.2026: "aber die App, was ist damit?"): die App liest während des Laufs aus ihrem Ordner - er bleibt
     * geschützt. Gefunden wird er am festen Ort ODER dort, wohin ihre Kachel zeigt (z. B. homebrew auf einem USB-Laufwerk) - immer nur
     * mit unserer Markierung darin. */
    const char *app_ort = app_ort_aus_kachel(k);
    const char *app = app_marke(k, "/user/data/homebrew/PSCL00001") ? "/user/data/homebrew/PSCL00001" : app_ort && app_marke(k, app_ort) ? app_ort : NULL;
    if (app) {
        /* Codex-Prüfung 565 (2): nur der feste Ort wird am Ende über den Hintergrundteil entfernt (start/selbstweg.c, kern_selbst_entfernen
         * stellt ihn zurück) - eine App an einem anderen Ort (laut Kachel) wird nur geschützt, nie von der Selbstentfernung gelöscht */
        if (!strcmp(app, "/user/data/homebrew/PSCL00001")) eigen(k, app); else schuetze(k, app);
        /* Codex-Prüfung 530: die Kachel nur schützen (nie selbst löschen) - entfernt wird sie nur vom Hintergrundteil, der vorher
         * prüft, dass sie auf unsere App zeigt (start/selbstweg.c) */
        schuetze(k, "/user/app/PSCL00001");
        schuetze(k, "/user/appmeta/PSCL00001");
        schuetze(k, "/system_data/priv/appmeta/PSCL00001");
        /* NEU 1.4 (PS5-Test 25.11.2026 22:49: "PS5 Cleanup | Web-Zwischenspeicher" war als einziger Teil von PS5 Cleanup NICHT gesperrt und wurde
         * um 21:37 mit gelöscht): der Web-Zwischenspeicher der App gehört zu ihr - geschützt, entfernt nur beim Deinstallieren (selbstweg.c) */
        schuetze(k, "/system_data/httpcache/nobackup/PSCL00001");
        /* NEU 1.4 (PS5-Test 25.11.2026: die App-Kachel stand als "Gesperrt - ... Ort von PS5 Cleanup unklar" unter Spiele): in der Liste
         * gilt sie als PS5 Cleanup selbst. Nur Anzeige - gelöscht wird hier weiterhin nichts, "eigene" bleibt unverändert. */
        /* Codex-Prüfung 535: nur, wenn die Kachel nachweislich auf unsere App zeigt (ShadowMounts mount.lnk) - sonst bleibt die Anzeige wie vorher */
        if (app_ort && txt_gleich_ci(app_ort, app)) {   /* die Kachel zeigt nachweislich auf unsere App */
            sl_add(A, &k->SCHUTZ.app_teile, "/user/app/PSCL00001"); sl_add(A, &k->SCHUTZ.app_teile, "/user/appmeta/PSCL00001");
            sl_add(A, &k->SCHUTZ.app_teile, "/system_data/priv/appmeta/PSCL00001");
            sl_add(A, &k->SCHUTZ.app_teile, "/system_data/httpcache/nobackup/PSCL00001");   /* NEU 1.4 */
        }
    }
    k->SUCHE_TEIL = KERN_SUCHE_TEILE;   /* Fortschritt (nur Anzeige): die Sicherheitsprüfung ist fertig */
    /* NEU 1.4 (#312): "unsicher" sperrt nichts mehr. Bis hier wurden ALLE Homebrew-Daten gesperrt, wenn nicht feststand, wo PS5 Cleanup
     * liegt - die .elf läuft im Arbeitsspeicher (ihr Ort ist egal), die App ist oben über ihre Markierung geschützt. */
    k->SCHUTZ.unsicher = false;
}

/* Liegt a in b (oder ist a == b)?  Pfade wie in 1.0.5 ohne Groß/klein verglichen. */
static bool in_oder_gleich(const char *a, const char *b)
{
    size_t lb = strlen(b);
    if (strlen(a) < lb) return false;
    char *kopf = strndup(a, lb);
    bool g = txt_gleich_ci(kopf, b);
    free(kopf);
    return g && (a[lb] == 0 || a[lb] == '/');
}
static bool hat_homebrew_teil(const char *p)
{
    return h_m(p, "(^|/)homebrew(/|$)");
}

/* Darf p NICHT gelöscht werden?  p selbst geschützt, in etwas Geschütztem,
 * oder ein Ordner, der etwas Geschütztes enthält. */
bool kern_selbstschutz_gesperrt(kern *k, const char *p)
{
    if (p && kern_sicherung_pfad(p)) return true;   /* NEU 1.9: die Sicherung von PS5 Cleanup bleibt immer */
    if (!k->SCHUTZ.aktiv || !p) return false;
    if (k->SCHUTZ.frei)        /* Selbstentfernung am Ende: eigene Pfade (und ihr Inhalt) sind frei, alles andere bleibt geschützt */
        for (int i = 0; i < k->SCHUTZ.eigene.n; i++) if (in_oder_gleich(p, k->SCHUTZ.eigene.e[i])) return false;
    for (int i = 0; i < k->SCHUTZ.pfade.n; i++) {
        const char *q = k->SCHUTZ.pfade.e[i];
        if (in_oder_gleich(p, q) || in_oder_gleich(q, p)) return true;
    }
    if (k->SCHUTZ.unsicher) {
        if (in_oder_gleich(p, "/user/data") || in_oder_gleich("/user/data", p)) return true;
        if (hat_homebrew_teil(p)) return true;
    }
    return false;
}

bool kern_selbst_app(kern *k, const char *p)
{
    if (!k->SCHUTZ.aktiv || !p) return false;
    for (int i = 0; i < k->SCHUTZ.app_teile.n; i++) if (in_oder_gleich(p, k->SCHUTZ.app_teile.e[i])) return true;
    return false;
}

bool kern_selbst_eigen(kern *k, const char *p)
{
    if (!k->SCHUTZ.aktiv || !p) return false;
    for (int i = 0; i < k->SCHUTZ.eigene.n; i++) if (in_oder_gleich(p, k->SCHUTZ.eigene.e[i])) return true;
    return false;
}

bool kern_selbstschutz_unlesbar(kern *k, const char *p)
{
    if (!k->SCHUTZ.aktiv || !p) return false;
    for (int i = 0; i < k->SCHUTZ.unlesbar.n; i++) if (in_oder_gleich(p, k->SCHUTZ.unlesbar.e[i])) return true;
    return false;
}
/* Darf p in der Liste angeboten werden?  (geschützt oder darin: nein) */
bool kern_selbstschutz_anbieten(kern *k, const char *p) { return !kern_selbstschutz_gesperrt(k, p); }

/* Liegt etwas Geschütztes echt unterhalb von p?  -> Ordner wird aufgeklappt */
bool kern_selbstschutz_enthaelt(kern *k, const char *p)
{
    if (!k->SCHUTZ.aktiv) return false;
    for (int i = 0; i < k->SCHUTZ.pfade.n; i++) {
        const char *q = k->SCHUTZ.pfade.e[i];
        if (!txt_gleich_ci(q, p) && in_oder_gleich(q, p)) return true;
    }
    return false;
}

/* NEU 1.0.8 (F1, da_Chris86s Bilder vom 04.11.2026): je Ablauf richtig - die vollständige Bereinigung entfernt PS5 Cleanup ganz zum Schluss,
 * nach einer eigenen Auswahl fragt es am Ende (bis 1.0.7 hieß es auch dort "wird ganz zum Schluss entfernt") */
const char *kern_selbstschutz_hinweis(kern *k, bool komplett)
{
    if (!k->SCHUTZ.aktiv) return "";
    if (komplett) {
        if (k->SCHUTZ.unsicher)
            return T("PS5 Cleanup bleibt während der Bereinigung erhalten und wird ganz zum Schluss entfernt. Weil nicht sicher feststellbar war, wo PS5 Cleanup liegt, sind alle Homebrew-Daten gesperrt.",
                     "PS5 Cleanup stays during the cleanup and is removed at the very end. Because it could not be determined for sure where PS5 Cleanup is located, all homebrew data is locked.");
        return T("PS5 Cleanup bleibt während der Bereinigung erhalten und wird ganz zum Schluss entfernt.", "PS5 Cleanup stays during the cleanup and is removed at the very end.");
    }
    if (k->SCHUTZ.unsicher)
        return T("PS5 Cleanup bleibt während der Bereinigung erhalten. Am Ende fragt es, ob es sich auch selbst entfernen soll. Weil nicht sicher feststellbar war, wo PS5 Cleanup liegt, sind alle Homebrew-Daten gesperrt.",
                 "PS5 Cleanup stays during the cleanup. At the end it asks whether to remove itself too. Because it could not be determined for sure where PS5 Cleanup is located, all homebrew data is locked.");
    return T("PS5 Cleanup bleibt während der Bereinigung erhalten. Am Ende fragt es, ob es sich auch selbst entfernen soll.", "PS5 Cleanup stays during the cleanup. At the end it asks whether to remove itself too.");
}

/* NEU 1.0.10 (Rückmeldung, Meldung 10.11.2026 10:27: "Nicht geprüfte Ordner: 311" - aber wo und warum?): die nicht lesbaren Ordner der
 * letzten Suche nach Bereich und Grund zusammengezählt, z. B. "app4.EACCES*280~data.tief*3". Nur Kürzel aus festen Listen - keine Pfade,
 * keine Namen, keine Kennungen ("app4" = App-Ordner eines PS4-Spiels, "app5" = PS5-Spiel, "appx" = andere Kennung). */
static const char *rm_bereich(const char *p)
{
    static const struct { const char *vor, *kz; bool kennung; } B[] = {
        { "/user/app/", "app", true }, { "/user/patch/", "patch", true }, { "/user/addcont/", "dlc", true }, { "/user/appmeta/", "meta", true },
        { "/system_data/priv/appmeta/", "meta", true }, { "/user/data/", "data", false }, { "/data/", "data", false }, { "/user/home/", "home", false },
        { "/user/av_contents/", "av", false }, { "/user/temp", "tmp", false }, { "/user/download/", "dl", false }, { "/user/license", "lic", false },
        { "/system_ex/", "sysex", false }, { "/system_data/", "sys", false }, { M2 "/", "m2", false }, { USB_ERW "/", "ext", false },
        { "/mnt/usb", "usb", false }, { "/user/", "user", false },
    };
    for (size_t i = 0; i < sizeof B / sizeof B[0]; i++) {
        size_t l = strlen(B[i].vor);
        if (strncmp(p, B[i].vor, l)) continue;
        if (!B[i].kennung) return B[i].kz;
        const char *id = p + l;
        static char kz[12];
        snprintf(kz, sizeof kz, "%s%s", B[i].kz, !strncmp(id, "CUSA", 4) ? "4" : (!strncmp(id, "PPSA", 4) ? "5" : "x"));
        return kz;
    }
    return "sonst";
}
int kern_rm_unlesbar(kern *k, char *aus, size_t n)
{
    char kz[24][28]; int anz[24]; int m = 0;
    for (int i = 0; i < k->SCHUTZ.diag.n; i++) {
        const char *p = k->SCHUTZ.diag.e[i], *g = "lesen";
        if (h_hat(&k->SCHUTZ.zu_tief, p)) g = "tief";
        else for (int j = 0; j < k->SCHUTZ.lese_fehler.n && j < k->SCHUTZ.lese_code.n; j++) if (!strcmp(k->SCHUTZ.lese_fehler.e[j], p)) { if (strcmp(k->SCHUTZ.lese_code.e[j], "?")) g = k->SCHUTZ.lese_code.e[j]; break; }
        char e[28]; snprintf(e, sizeof e, "%s.%s", rm_bereich(p), g);
        int j = 0; while (j < m && strcmp(kz[j], e)) j++;
        if (j == m) { if (m >= 24) continue; snprintf(kz[m], sizeof kz[m], "%s", e); anz[m] = 0; m++; }
        anz[j]++;
    }
    /* die häufigsten zuerst */
    for (int i = 0; i < m; i++) for (int j = i + 1; j < m; j++) if (anz[j] > anz[i]) { int a = anz[i]; anz[i] = anz[j]; anz[j] = a; char x[28]; memcpy(x, kz[i], 28); memcpy(kz[i], kz[j], 28); memcpy(kz[j], x, 28); }
    size_t l = 0; if (n) aus[0] = 0;
    int geschrieben = 0;
    for (int i = 0; i < m; i++) {
        int w = snprintf(aus + l, n - l, "%s%s*%d", l ? "~" : "", kz[i], anz[i]);
        if (w < 0 || (size_t)w >= n - l) { aus[l] = 0; break; }
        l += (size_t)w; geschrieben++;
    }
    return geschrieben;
}
/* NEU 1.0.10: Grund eines nicht lesbaren Ordners fürs Protokoll (EACCES ..., NULL = unbekannt) */
const char *kern_lese_grund(kern *k, const char *p)
{
    for (int j = 0; j < k->SCHUTZ.lese_fehler.n && j < k->SCHUTZ.lese_code.n; j++) if (!strcmp(k->SCHUTZ.lese_fehler.e[j], p)) return strcmp(k->SCHUTZ.lese_code.e[j], "?") ? k->SCHUTZ.lese_code.e[j] : NULL;
    return NULL;
}
