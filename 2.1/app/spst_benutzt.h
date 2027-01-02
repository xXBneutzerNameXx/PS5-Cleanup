/* PS5 Cleanup - ist ein Spielstand-Ordner gerade in Benutzung? Entscheidet allein aus der Liste der Einbindungen (getmntinfo), ohne selbst etwas
 * aufzurufen - so läuft derselbe Code auf der PS5 (app/plattform_ps5.c) und im PC-Test (test/kern/test_spst_benutzt.c).
 * Copyright (C) 2026-2027 da_Chris86 - Lizenz: GPL-3.0-or-later */
#ifndef SPST_BENUTZT_H
#define SPST_BENUTZT_H
#include <stdbool.h>
#include <string.h>
typedef struct { const char *von, *nach; } spst_einbindung;
static bool spst_kennung(const char *t)   /* AAAA12345 am Anfang von t */
{
    for (int i = 0; i < 9; i++) if (i < 4 ? (t[i] < 'A' || t[i] > 'Z') : (t[i] < '0' || t[i] > '9')) return false;
    return true;
}
/* 1 = in Benutzung (*wo: woran man es sieht), 0 = nein */
static int spst_benutzt(const spst_einbindung *m, int n, const char *ordner, const char *titel, const char **wo)
{
    size_t ol = strlen(ordner), tl = strlen(titel);
    for (int i = 0; i < n; i++) if (strncmp(m[i].von, ordner, ol) == 0 && (m[i].von[ol] == '/' || m[i].von[ol] == 0)) { *wo = m[i].nach; return 1; }
    bool kennung = tl == 9 && spst_kennung(titel);
    for (int i = 0; i < n; i++) {
        /* Sandbox eines laufenden Spiels: /mnt/sandbox/<Kennung>_000/..., /mnt/sandbox/pfsmnt/<Kennung>-app0 - nur dort (ShadowMount hängt Spiel-Abbilder
         * dauerhaft unter /mnt/shadowmnt ein, das ist kein laufendes Spiel) */
        const char *nach = m[i].nach;
        if (strncmp(nach, "/mnt/sandbox/", 13) != 0) continue;
        if (kennung) {
            for (const char *s = strstr(nach, titel); s; s = strstr(s + 1, titel))
                if ((s == nach || s[-1] == '/') && (s[tl] == '_' || s[tl] == '-' || s[tl] == '/' || s[tl] == 0)) { *wo = nach; return 1; }
            continue;
        }
        /* NEU 2.1 (F-119, #13 und #4208: Ordner "_tmp_sdmemory" neben den Spielen): der Name sagt nicht, welchem Programm er gehört. Bis 2.0 hieß es dann immer
         * "nicht prüfbar" und er blieb für immer liegen. Jetzt: ist gar kein Spiel und keine App offen, benutzt ihn auch keins. Sonys eigene Programme
         * (NPXS) laufen immer, PS5 Cleanup selbst (App PSCL00001, Vollbild der ELF PSCL00002 - .44, 2.1.2027) benutzt ihn nicht */
        const char *s = nach + 13; if (strncmp(s, "pfsmnt/", 7) == 0) s += 7;
        if (spst_kennung(s) && strncmp(s, "NPXS", 4) != 0 && strncmp(s, "PSCL0000", 8) != 0) { *wo = nach; return 1; }
    }
    return 0;
}
#endif
