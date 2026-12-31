/* PS5 Cleanup - liegt im Ordner eines nicht mehr eingetragenen Spiels noch ein Spiel? (nur lesen)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Bis 1.7 in app/plattform_ps5.c (rest_ordner_leer, NEU 1.3 Meldung #87): nur ein leerer oder fehlender Ordner galt als "kein Spiel".
 * NEU 1.8 (#1443, da_Chris86 10.12.2026 "was bringt es wenn wir die 9 alten spiele nicht löschen"): in /user/app/PPSA08330 (God of War
 * Ragnarök) lagen nur noch Arbeitsdateien von Sonys Update-Einspielung vom November 2022 - delta.pkg 64 KB, latest.pbm,
 * latest.pbm.backup, patch_disc.relocinfo, latest_deltasource.map (zusammen 12 MB) -, kein Spiel (kein app.pkg, kein eboot.bin, kein
 * sce_sys). Sony führte die Kennung nicht mehr im Menü. Solche Dateien allein sind kein Spiel: der Ordner zählt wie leer.
 * Streng: nur genau diese Namen, nur gewöhnliche Dateien (keine Verknüpfung, kein Unterordner). Alles andere zählt weiter als "es liegt
 * etwas darin" - dann bleibt alles, wie bisher.
 * Als eigene Datei, damit der PC-Test (test/kern/test_rest_ordner.c) genau diesen Code prüft. */
#ifndef REST_ORDNER_H
#define REST_ORDNER_H
#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

static int rest_ist_updatedatei(const char *n)
{
    static const char *const NAMEN[] = { "delta.pkg", "latest.pbm", "latest.pbm.backup", "patch_disc.relocinfo", "latest_deltasource.map", NULL };
    for (int i = 0; NAMEN[i]; i++) if (!strcmp(n, NAMEN[i])) return 1;
    return 0;
}
/* 1 = Ordner fehlt, ist leer oder enthält nur Update-Arbeitsdateien (*nur_update = 1, wenn welche da sind), 0 = es liegt etwas
 * anderes darin, -1 = nicht prüfbar */
static int rest_ordner_ohne_spiel(const char *p, int *nur_update)
{
    if (nur_update) *nur_update = 0;
    DIR *d = opendir(p);
    if (!d) return errno == ENOENT ? 1 : -1;
    struct dirent *e; int leer = 1, upd = 0;
    errno = 0;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (rest_ist_updatedatei(e->d_name)) {
            char q[1024]; struct stat st;
            if ((size_t)snprintf(q, sizeof q, "%s/%s", p, e->d_name) < sizeof q && lstat(q, &st) == 0 && S_ISREG(st.st_mode)) { upd = 1; errno = 0; continue; }
        }
        leer = 0; break;
    }
    if (leer && errno != 0) leer = -1;   /* Codex-Prüfung 459: ein Lesefehler ist nicht "leer" */
    closedir(d);
    if (leer == 1 && nur_update) *nur_update = upd;
    return leer;
}
#endif
