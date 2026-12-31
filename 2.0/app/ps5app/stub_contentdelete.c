/* PS5 Cleanup - Import-Beschreibung für Sonys libSceContentDelete (nur zum Binden der App, kommt nicht in die App)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 * Das SDK bringt für diese Bibliothek keine Beschreibung mit. Gebunden wird nur über die Namen: daraus entstehen die Kennungen (NID)
 * zoxb0wEChEM (sceContentDeleteInitialize) und qC3QW+AltHs (sceContentDeleteByPath) - dieselben, die die ELF benutzt
 * (app/plattform_ps5.c). app/ps5app/bauen_app.sh baut daraus libSceContentDelete.so (SONAME libSceContentDelete.sprx). */
int sceContentDeleteInitialize(const void *param) { (void)param; return 0; }
int sceContentDeleteByPath(const char *path) { (void)path; return 0; }
