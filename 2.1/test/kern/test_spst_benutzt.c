/* PS5 Cleanup - Test: Spielstand-Ordner in Benutzung (app/spst_benutzt.h, NEU 2.1, F-119). Alle Kennungen und das Konto sind erfunden.
 * Copyright (C) 2026-2027 da_Chris86 - Lizenz: GPL-3.0-or-later */
#include <stdio.h>
#include "../../app/spst_benutzt.h"
#define O "/user/home/0a1b2c3d/savedata_prospero/"
static int fehler = 0;
static void pruefe(const char *was, const spst_einbindung *m, int n, const char *titel, int soll)
{
    char o[200]; snprintf(o, sizeof o, O "%s", titel); const char *wo = "";
    int ist = spst_benutzt(m, n, o, titel, &wo); bool ok = ist == soll && (soll == 0 || wo[0]);
    printf("%s%s: %d %s\n", ok ? "OK   " : "FAIL ", was, ist, wo); if (!ok) fehler++;
}
#define N(x) (int)(sizeof x / sizeof x[0])
int main(void)
{
    /* was auf jeder Konsole eingehängt ist, dazu Sonys Programme und die offene App von PS5 Cleanup */
    static const spst_einbindung ruhe[] = { { "/dev/ssd0.user", "/user" }, { "/dev/nvme1", "/mnt/ext1" }, { "/system", "/mnt/sandbox/NPXS40112_000/system" }, { "/user", "/mnt/sandbox/NPXS40140_001/user" },
        { "/user/app/PSCL00001", "/mnt/sandbox/PSCL00001_000/app0" }, { "/dev/lvd3", "/mnt/sandbox/pfsmnt/PSCL00001-app0" },
        { "/user/app/PSCL00002", "/mnt/sandbox/PSCL00002_000/app0" }, { "/dev/lvd3", "/mnt/sandbox/pfsmnt/PSCL00002-app0" }, { "/data", "/mnt/sandbox/PSCL00002_000/data" }, { "/data/homebrew/PPSA20001", "/mnt/shadowmnt/PPSA20001" } };
    static const spst_einbindung spiel[] = { { "/dev/ssd0.user", "/user" }, { "/dev/lvd4", "/mnt/sandbox/pfsmnt/PPSA20001-app0" }, { "/dev/lvd4", "/mnt/sandbox/PPSA20001_000/app0" } };
    static const spst_einbindung spiel2[] = { { "/dev/lvd4", "/mnt/sandbox/CUSA20002_001/app0" } };
    static const spst_einbindung offen[] = { { "/dev/ssd0.user", "/user" }, { O "_tmp_sdmemory/sdimg_x", "/data/mnt_x" } };
    static const spst_einbindung offen2[] = { { O "PPSA20001/sdimg_x", "/data/mnt_x" } }, nachbar[] = { { O "_tmp_sdmemory2/sdimg_x", "/data/mnt_x" }, { O "PPSA200011/x", "/data/mnt_y" } };
    pruefe("Spiel, nichts offen", ruhe, N(ruhe), "PPSA20001", 0);
    pruefe("Spiel, es selbst läuft", spiel, N(spiel), "PPSA20001", 1);
    pruefe("Spiel, ein anderes läuft", spiel2, N(spiel2), "PPSA20001", 0);
    pruefe("Spiel, sein Spielstand ist eingehängt", offen2, N(offen2), "PPSA20001", 1);
    pruefe("Spiel, nur ein Ordner mit ähnlichem Namen ist eingehängt", nachbar, N(nachbar), "PPSA20001", 0);
    pruefe("_tmp_sdmemory, nichts offen (nur Sony und PS5 Cleanup)", ruhe, N(ruhe), "_tmp_sdmemory", 0);
    pruefe("_tmp_sdmemory, ein PS5-Spiel läuft", spiel, N(spiel), "_tmp_sdmemory", 1);
    pruefe("_tmp_sdmemory, ein PS4-Spiel läuft", spiel2, N(spiel2), "_tmp_sdmemory", 1);
    pruefe("_tmp_sdmemory, selbst eingehängt", offen, N(offen), "_tmp_sdmemory", 1);
    pruefe("_tmp_sdmemory, nur ein Ordner mit ähnlichem Namen ist eingehängt", nachbar, N(nachbar), "_tmp_sdmemory", 0);
    pruefe("neunstelliger Name ohne Spielnummer, Spiel läuft", spiel2, N(spiel2), "_tmp_1234", 1);
    pruefe("leere Liste", ruhe, 0, "_tmp_sdmemory", 0);
    printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
}
