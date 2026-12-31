/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.0 - Baustein Erkennung, Teil von kern/kern_suche.c: Rezept-Payloads, Bereiche, Namen nachtragen.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
static void rezept_payloads(kern *k)
{
    kern_rezept_aus(); REZ_K = k;
    REZ_UNVOLL = false; REZ_GRUND[0] = 0; REZ_GRUENDE = 0;
    k->MESS_REZ_DATEIEN = 0; k->MESS_REZ_BYTES = 0; k->MESS_REZ_VOLL = 0;   /* NEU 1.5 (#812) */
    sliste dateien = {0}, groessen = {0}; int listen = 0;
    rez_sammeln(k, "/user/data", 4, &listen, &dateien, &groessen);
    static const char *const SP[] = { "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7", "/mnt/ext0", "/mnt/ext1", NULL };
    for (int s = 0; SP[s] && dateien.n < REZ_DATEIEN; s++) {
        dliste *dl = NULL;
        VERSUCHE { dl = s_liste(k->S, SP[s], false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
        for (int i = 0; dl && i < dl->n && dateien.n < REZ_DATEIEN; i++) {   /* Sonys Ordner auf dem Speicher (user, system_data) nie */
            const datei *e = &dl->e[i];
            if (e->ist_link || h_m(e->name, "^(\\.|\\.\\.|user|system_data|lost\\+found|system)$") || rez_papierkorb(e->name)) continue;   /* NEU 1.6: kein Papierkorb */
            if (e->ist_ordner) rez_sammeln(k, VERB(A, SP[s], "/", e->name), 2, &listen, &dateien, &groessen);
            else rez_datei(k, SP[s], e, &dateien, &groessen);
        }
    }
    {   /* etaHEN-Plugin-Apps: Kachel mit eigenem Programm homebrew.elf im Systemordner (das eboot.bin daneben ist Sonys verschlüsselte Kopie) */
        dliste *dl = NULL;
        VERSUCHE { dl = s_liste(k->S, "/system_ex/app", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
        for (int i = 0; dl && i < dl->n && dateien.n < REZ_DATEIEN; i++) {
            if (!dl->e[i].ist_ordner || dl->e[i].ist_link || !h_m(dl->e[i].name, "^[A-Z]{4}\\d{5}$") || h_like(dl->e[i].name, "NPXS*")) continue;
            const char *o = VERB(A, "/system_ex/app/", dl->e[i].name);
            dliste *dd = NULL;
            VERSUCHE { dd = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dd = NULL; } ENDE_VERSUCHE;
            for (int j = 0; dd && j < dd->n; j++) if (!dd->e[j].ist_ordner && !dd->e[j].ist_link && h_gleich(dd->e[j].name, "homebrew.elf")) rez_datei(k, o, &dd->e[j], &dateien, &groessen);
        }
    }
    if (dateien.n >= REZ_DATEIEN || listen >= REZ_LISTEN) { REZ_UNVOLL = true; k->MESS_REZ_VOLL = 1; }   /* nicht alles angesehen */
    long long summe = 0, rez_gesamt = 0;
    for (int i = 0; i < groessen.n; i++) { rez_gesamt += atoll(groessen.e[i]); if (rez_gesamt > REZ_GESAMT_MAX) { rez_gesamt = REZ_GESAMT_MAX; break; } }
    int rez_sek = REZ_ZEIT_S;   /* NEU 1.8 (#1391): Lesezeit für alle Programme zusammen */
    {   const char *tz = getenv("TEST_REZ_ZEIT_MS");
        double s = tz && *tz ? (double)atol(tz) / 1000.0 : (double)REZ_ZEIT_S;   /* Test: "0" = Zeit gleich um */
        if (tz && *tz) rez_sek = (int)(atol(tz) / 1000);
        REZ_ZEIT_AUS = false; REZ_BIS = rez_jetzt() + s;
    }
    mtab doppelt = mt_neu(true);   /* Ordner, die zwei Programme für sich wählen - gilt für keins */
    merk_laden(k); MERK_TREFFER = MERK_NEU = MERK_GELESEN = 0;   /* NEU 1.9 (21.12.2026): Merkliste */
    mtab merk_jetzt = mt_neu(true);
    uint64_t merk_t0 = 0; { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); merk_t0 = (uint64_t)ts.tv_sec * 1000 + (uint64_t)(ts.tv_nsec / 1000000); }
    sliste kstuff_z = {0};         /* NEU 1.6 (#76b) */
    /* NEU 1.9 (Haertetest 19.12.2026): kleinste Programmdatei zuerst - vorher in Fundreihenfolge, und die erste zu grosse beendete das
     * Lesen fuer alle folgenden, auch fuer kleine */
    int *rord = a_hole(A, sizeof(int) * (size_t)(dateien.n > 0 ? dateien.n : 1));
    long long *rgr = a_hole(A, sizeof(long long) * (size_t)(dateien.n > 0 ? dateien.n : 1));
    for (int i = 0; i < dateien.n; i++) { rgr[i] = atoll(groessen.e[i]); rord[i] = i; }
    for (int i = 1; i < dateien.n; i++) {   /* Einfuegen - hoechstens REZ_DATEIEN Eintraege */
        int v = rord[i], j = i - 1;
        while (j >= 0 && (rgr[rord[j]] > rgr[v] || (rgr[rord[j]] == rgr[v] && strcmp(dateien.e[rord[j]], dateien.e[v]) > 0))) { rord[j + 1] = rord[j]; j--; }
        rord[j + 1] = v;
    }
    k->SUCHE_TEIL = 0; k->SUCHE_SCHRITT = 10;   /* NEU 1.6: Fortschritt beim Lesen der Programme (nur Anzeige) */
    /* NEU 2.0 (28.12.2026): lesen_parallel.c liest alles Nötige vorab, jedes Laufwerk für sich. Ausgewertet wird danach hier - in derselben Reihenfolge
     * und mit denselben Regeln wie bisher, das Ergebnis hängt also nicht davon ab, welcher Faden zuerst fertig war */
    rez_vor *vor = rez_vorab_lesen(k, &dateien, rord, rgr);
    long long selbst_da = 0, selbst_ges = 0;   /* nur ohne Leser: Fortschritt wie vor 2.0 (Prüfung 766 P3-2c) */
    if (!REZ_VORAB) { for (int o = 0; o < 4; o++) { selbst_ges += k->SUCHE_LW_GES[o]; k->SUCHE_LW_DA[o] = 0; } k->SUCHE_TEIL = 0; }
    for (int ri = 0; ri < dateien.n; ri++) {
        const int i = rord[ri];
        const char *p = dateien.e[i];
        basis_wo_setzen("Nachschauen, Programme lesen", "scan, reading programs", p);   /* NEU 1.8 */
        long long gr = atoll(groessen.e[i]);
        if (summe + gr > REZ_GESAMT_MAX) { REZ_UNVOLL = true; k->MESS_REZ_VOLL = 1; kern_melde(k, T("Programme lesen: Grenze erreicht – weitere werden nicht gelesen.", "Reading programs: limit reached – no more are read.")); break; }
        rez_vor *v = &vor[i];
        const bool selbst = !v->merk && !v->da;   /* nicht vorab gelesen: Lesezeit um - oder nur als Besitzer lesbar (dann jetzt hier) */
        if (selbst && (REZ_ZEIT_AUS || rez_jetzt() > REZ_BIS)) { REZ_ZEIT_AUS = true; continue; }   /* NEU 1.8 (#1391); 2.0: schon Gelesenes zählt trotzdem */
        summe += gr;
        k->MESS_REZ_DATEIEN++; k->MESS_REZ_BYTES = summe;   /* NEU 1.5 (#812) */
        rscan st = { k, NULL, mt_neu(true), mt_neu(true), mt_neu(true), {0}, 0, false, false, false, false };
        st.pw = 0xcbf29ce484222325ULL;   /* NEU 1.8 */
        mt_setze(A, &PROG_ALLE, a_kopie(A, p), (void *)1);
        long long mzt = v->mzt;   /* NEU 1.9: Merkliste - gleiche Größe und Zeit: nicht noch einmal lesen */
        const char *mw = v->mw;
        int r = -1; bool aus_merk = false;
        if (v->merk) { st.a = arena_neu(); aus_merk = merk_uebernehmen(mw, gr, mzt, &st, &r); }
        if (aus_merk) MERK_TREFFER++;
        else {
            if (v->da) { arena *la = st.a; st = v->st; st.a = la; r = s_stuecke_ergebnis(k->S, p, v->antw); }
            else {
                if (!st.a) st.a = arena_neu();
                REZ_FORT_BASIS = selbst_da; REZ_FORT_GESAMT = selbst_ges;
                r = s_stuecke(k->S, p, BELEG_STUECK, rez_weiter, &st);
                if (selbst_ges > 0) { int o = kern_pfad_ort(p); selbst_da += gr; if (o >= 0 && o < 4) k->SUCHE_LW_DA[o] += gr; }
            }
            MERK_GELESEN++;
            if (mzt >= 0 && !st.abbruch && !st.voll_zeit && r >= 0) { mw = merk_wert(&st, gr, mzt, r); if (mw) MERK_NEU++; }   /* Lesezeit um oder nicht lesbar (z. B. Laufwerk antwortet nicht): nicht merken - beim nächsten Mal neu versuchen */
            else mw = NULL;
        }
        if (mw) mt_setze(A, &merk_jetzt, a_kopie(A, p), (void *)mw);
        if (r >= 0 && !st.voll && !st.abbruch && st.gelesen == gr)   /* NEU 1.8: nur ganz gelesene Dateien bekommen einen Schlüssel */
            mt_setze(A, &PROG_SCHL, a_kopie(A, p), (void *)a_fmt(A, "%lld:%016llx", gr, st.pw));
        if (r >= 0 && !st.voll && !st.unvoll && !st.ende_offen && !st.abbruch && st.gelesen == gr) {   /* NEU 1.8: welche Ordner sie nennt (vollständig) */
            size_t ln = 2;
            for (int j = 0; j < st.zahl.n; j++) ln += strlen(st.zahl.e[j].k) + 1;
            for (int j = 0; j < st.nur_genannt.n; j++) ln += strlen(st.nur_genannt.e[j].k) + 1;
            char *t = a_hole(A, ln), *w = t; *w++ = '|';
            for (int j = 0; j < st.zahl.n; j++) { size_t l2 = strlen(st.zahl.e[j].k); memcpy(w, st.zahl.e[j].k, l2); w += l2; *w++ = '|'; }
            for (int j = 0; j < st.nur_genannt.n; j++) { size_t l2 = strlen(st.nur_genannt.e[j].k); memcpy(w, st.nur_genannt.e[j].k, l2); w += l2; *w++ = '|'; }
            *w = 0;
            mt_setze(A, &PROG_NENNT, a_kopie(A, p), t);
        }
        if (st.kng || h_m(h_blatt(A, p), "(?i)kstuff"))   /* NEU 1.6 (#76b): jede kstuff-Datei mit ihrer Art ins Protokoll */
            sl_add(A, &kstuff_z, VERB(A, "   ", p, " – ", st.kng ? (st.kngv[0] ? VERB(A, "Kstuff-NG ", st.kngv) : "Kstuff-NG")
                                                           : r < 0 ? T("nicht lesbar", "not readable")
                                                           : st.voll ? T("nicht ganz gelesen – kein Kstuff-NG-Merkmal gefunden", "not read completely – no Kstuff-NG mark found")
                                                           : T("kein Kstuff-NG (älteres kstuff)", "not Kstuff-NG (older kstuff)")));
        const char *best = NULL; intptr_t max = 0, zweit = 0;
        if (r >= 0 && !st.abbruch)
            for (int j = 0; j < st.zahl.n; j++) {
                const char *n = st.zahl.e[j].k; intptr_t c = (intptr_t)st.zahl.e[j].v;
                if (!REZ_UNVOLL && !mt_hat(&REZ_GENANNT, n)) { if (REZ_GENANNT.n >= REZ_GENANNT_MAX) rez_unvoll(TP("zu viele genannte Ordner", "too many named folders"), p, NULL); else mt_setze(A, &REZ_GENANNT, a_kopie(A, n), (void *)1); }
                if (rez_gemeinsam(n)) continue;
                if (c > max) { zweit = max; max = c; best = n; } else if (c > zweit) zweit = c;
            }
        for (int j = 0; j < st.nur_genannt.n && !REZ_UNVOLL; j++) if (!mt_hat(&REZ_GENANNT, st.nur_genannt.e[j].k)) {
            if (REZ_GENANNT.n >= REZ_GENANNT_MAX) rez_unvoll(TP("zu viele genannte Ordner", "too many named folders"), p, NULL); else mt_setze(A, &REZ_GENANNT, a_kopie(A, st.nur_genannt.e[j].k), (void *)1); }
        if (st.voll || st.unvoll || r < 0) rez_unvoll(r < 0 ? TP("nicht lesbar", "not readable") : st.voll ? TP("nur teilweise gelesen (Grenze je Datei)", "only partly read (limit per file)") : TP("Inhalt nicht ganz auswertbar", "content not fully evaluated"), p, NULL);   /* nicht alles gelesen bzw. gezählt: keine Aussage "von keinem Programm genannt" */
        if (k->abbruch) st.abbruch = true;
        best = (best && !st.voll && max >= 2 && max >= 2 * zweit) ? a_kopie(A, best) : NULL;
        bool abbruch = st.abbruch;
        arena_frei(st.a);
        if (abbruch) { rez_vorab_frei(); wirf(AUSN_ABBRUCH, ""); }
        if (!best) continue;
        {   /* NEU 1.3: fürs Bild der Daten-Zeile - jedes Programm, das diesen Ordner als seinen eigenen nennt (bild_programme) */
            sliste *bp = mt_hole(&k->BILD_PROG, best);
            if (!bp) { bp = a_hole(A, sizeof *bp); memset(bp, 0, sizeof *bp); mt_setze(A, &k->BILD_PROG, best, bp); }
            if (bp->n < 8 && !sl_enthaelt(bp, p)) sl_add(A, bp, a_kopie(A, p));
        }
        /* bekannte Programme (Liste) behalten ihre Zuordnung - das Rezept ergänzt nur (REZ_AN ist hier noch aus: nur die Liste zählt).
         * Prüfung 692 (P3-1): ein Ordner aus PROG_DATEN (bekannt, aber ohne Kennung und ohne Kachel) bleibt für das Rezept offen - sonst
         * stand er nicht mehr im Block seiner Programmdatei (lpz bei lpz_framegen.elf), sobald er in der Liste steht */
        {   const char *bid = NULL;
            if (tool_bekannt(k, best) || (kern_bekannte_app(best, &bid, NULL) && bid) || h_m(best, "(?i)^ps5cleanup")) continue; }
        rez_prog *rp = a_hole(A, sizeof *rp); rp->name = rez_name(k, p, &rp->id);
        {   sliste *al = mt_hole(&REZ_ALLE, best);   /* NEU 1.3: jeder, der ihn als eigenen hat (beleg_fremder_ordner) */
            if (!al) { al = a_hole(A, sizeof *al); memset(al, 0, sizeof *al); mt_setze(A, &REZ_ALLE, best, al); }
            sl_add(A, al, VERB(A, rp->name ? rp->name : "", "\t", rp->id ? rp->id : "", "\t", p)); }   /* 1.3: dritter Teil = Pfad des Programms (rez_selbst) */
        if (mt_hat(&doppelt, best)) continue;
        rez_prog *alt = mt_hole(&REZ, best);
        if (alt && strcmp(alt->name, rp->name) != 0) {
            mt_setze(A, &doppelt, best, (void *)1);                 /* zwei verschiedene Programme: keins */
            mt_setze(A, &REZ, best, NULL);
            continue;
        }
        if (!alt) mt_setze(A, &REZ, best, rp);
    }
    rez_vorab_frei(); REZ_FORT_GESAMT = 0;
    REZ_BIS = 0;
    if (MERK_PFAD[0]) {   /* NEU 1.9: Merkliste schreiben (nur wenn sich etwas geändert hat) und im Protokoll sagen, was sie gebracht hat */
        if (!k->abbruch) {   /* Prüfung 715 P3-4c: auch bei "Lesezeit um" - was ganz gelesen ist, wird gemerkt, nicht Besuchtes bleibt wie es war */
            if (REZ_ZEIT_AUS) for (int i = 0; i < MERK.n; i++) if (!mt_hat(&merk_jetzt, MERK.e[i].k)) mt_setze(A, &merk_jetzt, MERK.e[i].k, MERK.e[i].v);
            merk_schreiben(k, &merk_jetzt);
        }
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t ms = (uint64_t)ts.tv_sec * 1000 + (uint64_t)(ts.tv_nsec / 1000000) - merk_t0;
        kern_melde(k, a_fmt(A, TP("Merkliste: %d Programmdateien wie beim letzten Mal (nicht gelesen), %d neu gelesen (%llu ms)",
                                  "Note list: %d program files as last time (not read), %d read anew (%llu ms)"), MERK_TREFFER, MERK_GELESEN, (unsigned long long)ms));
    }
    for (int j = 0; j < PROG_SCHL.n; j++) {   /* NEU 1.8: welche installierte App bringt welche Programmdatei mit */
        htreffer m = h_mt(A, PROG_SCHL.e[j].k, "^(?:/user/data/homebrew|/mnt/(?:ext|usb)\\d+/homebrew)/([A-Z]{4}\\d{5})/");
        if (!m.ok) continue;
        const char *t = app_titel(k, m.gr[1]);
        if (!t || !t[0]) continue;
        const char *s = PROG_SCHL.e[j].v;
        sliste *l = mt_hole(&PROG_APPS, s);
        if (!l) { l = a_hole(A, sizeof *l); memset(l, 0, sizeof *l); mt_setze(A, &PROG_APPS, s, l); }
        if (!sl_enthaelt(l, m.gr[1])) sl_add(A, l, a_kopie(A, m.gr[1]));
    }
    if (REZ_ZEIT_AUS) {   /* NEU 1.8 (#1391): nie still - im Protokoll steht, dass nicht alles gelesen wurde */
        REZ_UNVOLL = true; k->MESS_REZ_VOLL = 3;
        kern_melde(k, a_fmt(A, T("Programme lesen: nach %d s aufgehört (langsamer Speicher) – weitere werden nicht gelesen, aus ihnen wird nichts zugeordnet.",
                                 "Reading programs: stopped after %d s (slow storage) – no more are read, nothing is assigned from them."), rez_sek));
    }
    REZ_AN = true;
    /* NEU 1.6 (#76b): welche kstuff-Dateien auf der Konsole liegen und ob es Kstuff-NG ist - ob kstuff gerade läuft, steht in "Läuft im Hintergrund" */
    if (kstuff_z.n) {
        kern_melde(k, T("kstuff-Dateien (an der Programmdatei erkannt):", "kstuff files (recognized from the program file):"));
        for (int i = 0; i < kstuff_z.n; i++) kern_melde(k, kstuff_z.e[i]);
    }
    /* fürs Protokoll: was PS5 Cleanup aus den Programmen selbst erkannt hat - NEU 1.0.10 (PS5-Test 11.11.2026 19:41): nur Ordner, die es
     * wirklich gibt (bis hier auch nur genannte, z. B. "PICO-8 -> /data/pico8" ohne den Ordner), und je Ordner eine Zeile (eine lange Zeile
     * wurde nach 500 Zeichen abgeschnitten) */
    sliste zl = {0};
    for (int i = 0; i < REZ.n; i++) if (REZ.e[i].v && s_existiert(k->S, VERB(A, "/user/data/", REZ.e[i].k)))
        sl_add(A, &zl, VERB(A, "   ", ((const rez_prog *)REZ.e[i].v)->name, " -> /data/", REZ.e[i].k));
    if (zl.n) {
        kern_melde(k, VERB(A, T("Ordner von Programmen ohne Kachel, erkannt an ihrer Programmdatei (", "Folders of programs without a tile, recognized from their program file ("),
                           a_fmt(A, "%d", zl.n), "):"));
        for (int i = 0; i < zl.n; i++) kern_melde(k, zl.e[i]);
    }
}
static void bereiche_107(kern *k)
{
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        /* jeder Jailbreak-Einstieg unter "Jailbreak" - auch die, die schon beim Merken markiert wurden (z. B. gemeinsame Spieldatei, Codex-Prüfung 37) */
        if (f->Jailbreak) { f->Kat = 7; continue; }
        /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: "PS5 Cleanup wird unter Spiele gelistet, nicht unter App"): auch eine GESPERRTE Kachel
         * (z. B. PS5 Cleanup selbst, eingetragen über mount.lnk -> /data/homebrew/<Kennung>) steht dort, wo ihre eigenen Angaben sie
         * hinstellen (Spiel oder App) - nur die Anzeige, die Sperre bleibt. Alles andere Gesperrte bleibt, wo es ist. */
        if (f->Gesperrt && !(f->Kat == 1 && f->Kachel)) continue;
        /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 zu Orbit Store: "Apps über ShadowMount unter Apps"): auch eine über ShadowMount
         * eingetragene Kachel (Quelle = Spieldatei), wenn ihre eigenen Angaben sagen, dass sie eine App ist - wie bei installierten Apps */
        if (f->Kat == 1 && (!(f->Quelle && f->Quelle[0]) || f->Kachel)) {
            for (int j = 0; j < f->PfadeBasis.n; j++) {
                htreffer m = h_mt(A, f->PfadeBasis.e[j], "/(app|patch|addcont)/([A-Z]{4}\\d{5})(/|$)");
                if (!m.ok) continue;
                app_titel(k, m.gr[2]);
                /* Codex-Prüfung 108 (P3): eine ShadowMount-Kachel bleibt, was sie ist (Art, Ampel, Hinweise wie unter Spiele) - Codex-Prüfung
                 * 109 (P3): auch ohne erreichbare Spieldatei (tote oder verschobene Kachel, Quelle leer); unter Spiele trägt nur sie .kachel */
                if (k->APP_ART == 2) { if (f->Kachel) f->KatHer = 1; f->Kat = 6; }
                break;
            }
        }
        /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 17:35 zum Spielekompressor: "ist unter spiele drin nicht unter apps bitte prüfen",
         * 19:13 "entscheidest du"): eine Tool-Kachel, die sich bei Sony als Spiel meldet (param.json "applicationCategoryType": 0 - auf
         * da_Chris86s PS5 nur PSGC50001 "Spielekompressor", alle anderen Tools 65536), steht wie im PS5-Menü unter Spiele. Regel vom
         * 02.11.2026: "ob Spiel oder App, bleibt so, wie die PS5 es anzeigt" - bis hier galt sie für alle Kacheln außer Tool-Kacheln. Der
         * ganze Block geht mit (kachel_bloecke: Daten-Ordner und Programmdateien folgen ihrer Kachel). Sie bleibt eine Tool-Kachel (KatHer 6:
         * Art, Ampel, Hinweise und Löschen wie unter Apps). Ohne Angabe oder mit einem anderen Wert bleibt sie unter Apps. */
        else if (f->Kat == 6 && f->Kachel && !f->KatHer && txt_beginnt(f->TextBasis, T("Tool-Kachel: ", "Tool tile: "))) {
            for (int j = 0; j < f->PfadeBasis.n; j++) {
                htreffer m = h_mt(A, f->PfadeBasis.e[j], "^/user/(?:app|appmeta)/([A-Z]{4}\\d{5})$");
                if (!m.ok) continue;
                app_titel(k, m.gr[1]);
                if (k->APP_ART == 1) { f->KatHer = 6; f->Kat = 1; }
                break;
            }
        }
        else if (f->Kat == 6 && f->Ort == ORT_INTERN && !f->Kachel && f->PfadeBasis.n > 0) {
            /* Codex-Prüfung 83: der Rest eines Tool-Ordners ohne seine PKG-Dateien (merke_pkg_ordner) zählt wie der Ordner selbst */
            htreffer m = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/(homebrew/)?([^/]+)$");
            if (!m.ok || h_m(m.gr[2], "(?i)\\.elf$")) continue;   /* ELF-Dateien bleiben unter Apps (Codex-Prüfung 39) */
            /* 02.11.2026: ob der Ordner zu einer Kachel gehört, entscheidet danach kachel_bloecke (gleiche Regeln für alle Kacheln) - er
             * kommt dann von hier aus unter seine Kachel; was zu keiner gehört, bleibt unter "Sonstiges" */
            /* 1.8 (da_Chris86 09.12.2026 15:33: "ich würde ihn unter Sonstiges legen"): die Startliste der Autoloader (ps5_autoloader,
             * ps5_autoloader_<App>) gehört zu keinem Programm und keinem Jailbreak - Sonstiges (kern_art.c autoload_liste) */
            if (!m.gr[1][0] && h_m(m.gr[2], "^ps5_autoloader(_[A-Za-z0-9]+)?$")) { f->Kat = 5; continue; }
            if (tool_bekannt(k, m.gr[2]) || (!m.gr[1][0] && kern_bekannte_app(m.gr[2], NULL, NULL))) continue;   /* 1.0.9 (#146): bekannte App-Ordner unter /data (nicht homebrew) */
            if (m.gr[1][0] && kern_hb_app(m.gr[2], NULL, NULL)) continue;   /* NEU 1.9: bekannte App-Ordner in /data/homebrew (HB_DATEN) */
            f->Kat = 5;
        }
    }
}

/* NEU 1.0.7 (da_Chris86 31.10.2026 12:49): ShadowMount-Kachel und Spieldatei als zwei Zeilen. Die Zeile "Spieldatei" steht direkt
 * hinter ihrer Kachel und wird nie selbst gelöscht - ist sie gewählt, nimmt die Kachel beim Löschen die Datei mit ("Spiel + Kachel",
 * kern_sm_nach_auswahl). Nur für eindeutig zugeordnete Spieldateien (f->Quelle gesetzt - mehrdeutige sind schon "nur Kachel"). */
/* NEU 1.0.10 (da_Chris86 12.11.2026 07:49, Codex-Prüfung 161 (1)): die Spieldatei-Zeile eines ShadowMount-Spiels ist der Starter eines Playden-
 * Spiels, wenn ihr Ordner /data/homebrew/FAKE78xxx die Bau-Angaben von Playdens Spiel-Kachel enthält (native-title-build.json mit Playdens
 * Kennzeichen "playden-publication-guard" und Regel-Ordner /data/playden/title-rule - Quellcode leolobato/playden-ps5 runtime/kit_manifest.cpp).
 * Nur dann gelb (kern_art.c) - ein fremdes Spiel, das zufällig so heißt, bleibt rot. Nur lesen, höchstens 16 KB. */
static void playden_starter_markieren(kern *k)
{
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->SmDatei || f->PfadeBasis.n != 1 || !h_m(f->PfadeBasis.e[0], "^/user/data/homebrew/FAKE78\\d{3}$") || !echter_ordner(k, f->PfadeBasis.e[0])) continue;
        const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
        const char *j = VERB(A, f->PfadeBasis.e[0], "/native-title-build.json");
        VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, j, 16384, &dd, &nn); d = dd; n = nn; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
        if (!ok || !d || n == 0) continue;
        const char *t = a_kopie_n(A, (const char *)d, n);
        /* Codex-Prüfung 162: dazu muss Playden das Spiel in seiner eigenen Liste führen (installs.json, playden_spiele) - ein fremdes
         * Spiel mit nachgemachten Angaben bleibt rot; ist die Liste nicht lesbar, bleibt der Starter rot wie jede Spieldatei */
        htreffer mi = h_mt(A, f->PfadeBasis.e[0], "(FAKE78\\d{3})$");
        if (mi.ok && h_hat(&PL_TITEL, mi.gr[1]) && strstr(t, "\"playden-publication-guard") && strstr(t, "/data/playden/title-rule")) f->PlaydenStarter = true;
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12): Kachel und Starter eines Playden-Spiels gehören zum Spiel (PlSpiel) - mit seinen Spieldateien
     * geht alles zusammen (kern_abhaengige_mitnehmen) und danach wird es aus Playdens Listen ausgetragen (kern_loeschen.c playden_austragen) */
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *g = k->bau.e[i];
        const char *id = NULL;
        if (g->KachelId && !g->SmDatei && h_hat(&k->PL_SPIELE, g->KachelId)) id = g->KachelId;
        else if (g->PfadeBasis.n == 1 && !g->Gesperrt) {   /* Codex-Prüfung 163 (7): Starter als ShadowMount-Spieldatei oder als gewöhnlicher Ordner */
            htreffer m = h_mt(A, g->PfadeBasis.e[0], "(?-i)^/user/data/homebrew/(FAKE78[0-9]{3})$");
            if (m.ok && h_hat(&k->PL_SPIELE, m.gr[1])) id = a_kopie(A, m.gr[1]);
        }
        if (id) { for (int q = 0; q < k->PL_SPIELE.n; q++) if (!strcmp(k->PL_SPIELE.e[q], id)) id = k->PL_SPIELE.e[q]; g->PlSpiel = id; }
    }
}
static void sm_spieldatei_zeilen(kern *k)
{
    pliste neu = {0};
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        pl_add(A, &neu, f);
        if (!f->Quelle || !f->Quelle[0] || f->SmDatei) continue;
        eintrag *d = a_hole(A, sizeof *d);
        d->Pfade = L1(A, f->Quelle); d->PfadeBasis = sl_kopie(A, &d->Pfade);
        d->Kat = f->Kat; d->KatHer = f->KatHer; d->Quelle = ""; d->Gesperrt = f->Gesperrt; d->SperrGrund = f->SperrGrund;   /* KatHer: NEU 1.0.8 (App über ShadowMount) */
        d->Ort = kern_pfad_ort(f->Quelle); d->Jailbreak = f->Jailbreak;
        d->NurEinzeln = f->NurEinzeln || d->Ort == ORT_USB_LAUFWERK;   /* Spieldatei auf dem USB-Stick: nur einzeln (wie bisher "Spiel + Kachel" nur ausdrücklich) */
        d->SmDatei = true; d->SmKachel = f;
        {   /* NEU 1.1 (Codex-Prüfung 345): App-Datenspeicher der Kachel - wie quelle_davor (kern_auswahl.c), für Größe und Vorschau */
            htreffer t = f->PfadeBasis.n > 0 ? h_mt(A, f->PfadeBasis.e[0], "^/user/app/([^/]+)$") : (htreffer){0};
            f->SmAppDaten = t.ok ? kern_app_daten(k, t.gr[1]) : NULL;
        }
        const char *v = kern_ort_vorsatz(f->Ort), *t = txt_beginnt(f->TextBasis, v) ? f->TextBasis + strlen(v) : f->TextBasis;
        int p = txt_index(t, ") - ");
        const char *name = p >= 0 ? a_kopie_n(A, t, (size_t)p + 1) : t;
        int sl = txt_letzter(f->Quelle, '/');
        d->Text = d->TextBasis = VERB(A, kern_ort_vorsatz(d->Ort), name, T(" - Spieldatei ", " - game file "), f->Quelle + (sl >= 0 ? sl + 1 : 0),
                                     f->Jailbreak ? kern_nur_einzeln_text() : "");
        pl_add(A, &neu, d);
    }
    k->bau = neu;
}

/* NEU 1.0.8 (PS5-Test 07.11.2026, L.A. Noire: Spielstand und Trophäen-Liste "unbekannt", obwohl die PKG-Datei des Spiels auf dem
 * USB-Laufwerk lag): die PKG-Dateien werden erst nach Spielständen und Trophäen gefunden. Darum trägt namen_nachtragen nach der Suche den
 * Namen aus dem Kopf einer PKG-Datei ein - nur bei Kennungen, die beim Anlegen ohne jeden Beleg "unbekannt" blieben (NAMEN_OFFEN,
 * NPWR_OFFEN), nie bei einem Widerspruch. Die Texte bekommen genau die Form, die sie mit einem Beleg von Anfang an gehabt hätten. Eine
 * Trophäen-Liste bekommt den Namen, wenn ihre TROPHY.TRP mit der Trophäen-Datei einer PKG-Datei übereinstimmt (Kopf mit Prüfsumme). */
static const char *ersetze_alle(kern *k, const char *t, const char *alt, const char *neu)
{
    if (!t || !strstr(t, alt)) return t;
    const char *aus = ""; size_t al = strlen(alt);
    for (const char *q = t; ; ) {
        const char *p = strstr(q, alt);
        if (!p) { aus = VERB(A, aus, q); break; }
        aus = VERB(A, aus, a_kopie_n(A, q, (size_t)(p - q)), neu);
        q = p + al;
    }
    return aus;
}
static bool kennung_zeichen(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; }
/* "<id...> (unbekannt)" -> "<id...> (<Name>, nicht mehr auf der Konsole)" (mit_name_art) bzw. "(<Name>)" in Texten, die selbst schon
 * "nicht mehr installiert" sagen (mit_name_kurz) - nur, wo die Kennung als eigenes Wort beginnt */
static const char *nachtrag_kennung(kern *k, const char *t, const char *id, const char *name)
{
    const char *mk = T("Spiel/App unbekannt", "game/app unknown");
    if (!strstr(t, mk) || !strstr(t, id)) return t;
    /* Aufnahmen (galerie_name): "<id> (Spiel nicht mehr auf der Konsole, unbekannt)" */
    t = ersetze_alle(k, t, VERB(A, id, T(" (Spiel nicht mehr auf der Konsole, ", " (game no longer on the console, "), mk, ")"),
                     VERB(A, name, " (", id, T(", Spiel nicht mehr auf der Konsole)", ", game no longer on the console)")));
    /* Fake-Lizenz: "Fake-Lizenz: EP...-<id>_00-... - unbekannt (Spiel nicht mehr installiert)". Codex-Prüfung 108 (P2): nur, wenn die Lizenz
     * selbst diese Kennung trägt - die erste Spielnummer nach "Fake-Lizenz: ", genau wie beim Anlegen (tm in kern_suche_funde) */
    const char *fl = strstr(t, T("Fake-Lizenz: ", "Fake license: "));
    if (fl) {
        htreffer lm = h_mt(A, fl, "([A-Z]{4}\\d{5})");
        if (lm.ok && !strcmp(lm.gr[1], id))
            t = ersetze_alle(k, t, VERB(A, " - ", mk, T(" (Spiel nicht mehr installiert)", " (game no longer installed)")),
                             VERB(A, " - ", name, T(" (Spiel nicht mehr installiert)", " (game no longer installed)")));
    }
    /* ohne "nicht mehr auf der Konsole": Texte, die selbst schon "nicht mehr installiert" sagen, und - Prüfer 110 - installierte Kennungen
     * ohne lesbaren Namen (wie name_belegt, Codex-Prüfung 45) */
    bool kurz = strstr(t, T(" (Spiel nicht mehr installiert)", " (game no longer installed)")) != NULL || mt_hat(&k->INSTALLIERT, id);
    const char *ende = VERB(A, " (", mk, ")"), *neu = VERB(A, " (", name, kurz ? "" : T(", nicht mehr auf der Konsole", ", no longer on the console"), ")");
    size_t il = strlen(id), el = strlen(ende);
    const char *aus = "", *q = t; bool geaendert = false;
    for (const char *p = strstr(q, id); p; p = strstr(p + il, id)) {
        if (p > t && kennung_zeichen(p[-1])) continue;
        const char *e = p + il;
        while (kennung_zeichen(*e)) e++;
        if (strncmp(e, ende, el) != 0) continue;
        aus = VERB(A, aus, a_kopie_n(A, q, (size_t)(e - q)), neu);
        q = e + el; geaendert = true;
        p = q - il;   /* weiter hinter dem ersetzten Stück */
    }
    return geaendert ? VERB(A, aus, q) : t;
}
static void namen_nachtragen(kern *k)
{
    if (k->PKG_NAMEN.n + k->PKG_TRP.n == 0) return;
    const char *mk = T("Spiel/App unbekannt", "game/app unknown");
    /* Trophäen-Listen (PS4): Kopf der TROPHY.TRP mit den Trophäen-Dateien der PKG-Dateien vergleichen - nur lesen, 96 Byte je Liste */
    k->NPWR_PKG = mt_neu(true);
    mtab nr = mt_neu(true);   /* NEU 1.0.8: Trophäen-Kennung -> Nummer der Liste im PKG (nur bei mehreren) */
    for (int i = 0; i < k->NPWR_OFFEN.n && k->PKG_TRP.n > 0; i++) {
        const char *np = k->NPWR_OFFEN.e[i].k;
        unsigned char b[96]; size_t len = 0;
        volatile bool ok = false;
        VERSUCHE { ok = s_lies_ab(k->S, VERB(A, "/user/trophy/conf/", np, "/TROPHY.TRP"), 0, sizeof b, b, &len) && len == sizeof b; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
        if (!ok) continue;
        char hex[sizeof b * 2 + 1];
        for (size_t j = 0; j < sizeof b; j++) snprintf(hex + 2 * j, 3, "%02x", b[j]);
        if (mt_hat(&k->PKG_TRP, hex)) mt_setze(A, &k->NPWR_PKG, np, mt_hole(&k->PKG_TRP, hex));
    }
    /* Codex-Prüfung 116 (P3): die Nummer für JEDE Liste ohne Nummer, deren Trophäen-Datei in einem PKG mit mehreren Listen steckt - auch wenn
     * ihr Name schon anders belegt ist (früheres Protokoll, Bilder). Nur lesen, 96 Byte je Liste. */
    for (int i = 0; i < k->bau.n && k->PKG_TRP_NR.n > 0; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Kat != 3 || f->ListeNr > 0) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            htreffer m = h_mt(A, f->PfadeBasis.e[j], "(?-i)^/user/trophy/conf/(NPWR\\d{5}_\\d{2})$");
            if (!m.ok || mt_hat(&nr, m.gr[1])) continue;
            unsigned char b[96]; size_t len = 0;
            volatile bool ok = false;
            VERSUCHE { ok = s_lies_ab(k->S, VERB(A, f->PfadeBasis.e[j], "/TROPHY.TRP"), 0, sizeof b, b, &len) && len == sizeof b; }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
            if (!ok) continue;
            char hex[sizeof b * 2 + 1];
            for (size_t q = 0; q < sizeof b; q++) snprintf(hex + 2 * q, 3, "%02x", b[q]);
            if (mt_hat(&k->PKG_TRP_NR, hex)) mt_setze(A, &nr, a_kopie(A, m.gr[1]), mt_hole(&k->PKG_TRP_NR, hex));
        }
    }
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:32, DRIVECLUB und DRIVECLUB BIKES): mehrere Listen aus EINEM PKG tragen den Namen des Spiels -
     * ihre Nummer im PKG unterscheidet sie ("DRIVECLUB™ – Trophäen-Liste 2"), wie bei installierten Spielen (NPWR_NR). Für Liste,
     * Fortschritt und dessen Kopie (Ordnername ohne Endung) */
    for (int i = 0; i < k->bau.n && nr.n > 0; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Kat != 3 || f->ListeNr > 0) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *b = npwr_basis(k, h_blatt(A, f->PfadeBasis.e[j]));
            if (mt_hat(&nr, b)) { f->ListeNr = (int)(intptr_t)mt_hole(&nr, b); break; }
        }
    }
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->TextBasis || !strstr(f->TextBasis, mk)) continue;
        const char *tb = f->TextBasis, *tx = f->Text ? f->Text : "";
        for (int j = 0; j < k->NPWR_PKG.n; j++) {
            const char *np = k->NPWR_PKG.e[j].k, *nm = k->NPWR_PKG.e[j].v;
            const char *alt = VERB(A, np, " (", mk, ")"), *neu = VERB(A, nm, " (", np, ")");
            tb = ersetze_alle(k, tb, alt, neu); tx = ersetze_alle(k, tx, alt, neu);
        }
        for (int j = 0; j < k->NAMEN_OFFEN.n; j++) {
            const char *id = k->NAMEN_OFFEN.e[j].k;
            if ((intptr_t)k->NAMEN_OFFEN.e[j].v != 1 || !mt_hat(&k->PKG_NAMEN, id)) continue;   /* 2 = Widerspruch (offen_merken) */
            const char *nm = mt_hole(&k->PKG_NAMEN, id);
            tb = nachtrag_kennung(k, tb, id, nm); tx = nachtrag_kennung(k, tx, id, nm);
        }
        if (tb != f->TextBasis) { f->TextBasis = tb; f->Text = tx; }
    }
}

/* NEU 1.9 (da_Chris86 14.12.2026, PS5-Test PS5 PC Game Launcher: /data/ps5pcgamelauncher mit Steam-Anmeldung und drei Spielen stand als
 * EIN roter Eintrag "Einstellungen und vermutlich eigene Spiele ..." - ein Spiel ließ sich nicht einzeln löschen, nur alles samt Anmeldung;
 * "genau das, was bei PS5 Cleanup niemals passieren soll"): allgemeine Regel statt Sonderfall je App - PS5 Cleanup liest die Ordnung, die
 * eine App in ihrem Datenordner hinterlässt.
 * Stufe 1: Ein Datenordner /user/data/<X>, der einen nicht leeren Sammelordner (WICHTIG_ORDNER_RX: games, saves, roms, backups ...) enthält,
 * ist nicht mehr ein Stück - jedes Ding in so einem Sammelordner wird ein eigener Eintrag im selben Block.
 * Stufe 2: Trägt das Ding eine Kennung (steam-320, gog_1207, PPSA12345), kommt alles im selben Datenordner bis 3 Ebenen tief, das genau so
 * heißt (auch mit Endung, oder nur die Nummer ab 3 Stellen), in DENSELBEN Eintrag - Spielstände und Cloud-Abgleich gehen nie getrennt. Passt
 * etwas zu zwei Dingen, bleibt es beim Eintrag der App (lieber ein Rest bleibt, als dass zu viel gelöscht wird).
 * Prüfung 677 (P2): Eine reine Zahl (001, 2026, 20261214) ist keine Kennung - sie zählt nur mit einer Vorsilbe (steam-, gog_ ...); sonst
 * bekäme backups/2026 auch screenshots/2026. Mehrdeutig wird gegen die Gruppen VOR dem Streichen geprüft (vorher blieb ein Treffer beim
 * zweiten Ding stehen). Der Datenordner wird für alle Dinge nur einmal gelesen (vorher je Ding neu). Was nicht zerlegt wird, steht mit
 * Grund im Protokoll (kein stummer Abbruch).
 * Nur Aufteilen: der Schritt läuft nach der Zuordnung zu den Apps (Block, Bereich, Ort bleiben wie beim Eintrag), nimmt nichts dazu, was
 * vorher nicht im Eintrag war, und lässt alles, was sich nicht sauber herauslösen lässt (Verknüpfung, nicht lesbar), im Eintrag der App.
 * Art und Schutz wie der Datenordner (ToolOrdner): rot, nur einzeln. Für jede App gleich, ohne Namenslisten. */
static const char *dt_ohne_endung(kern *k, const char *n, bool datei)
{
    if (!datei) return n;
    const char *pkt = strrchr(n, '.');
    if (!pkt || pkt == n || !h_m(pkt + 1, "^[A-Za-z0-9]{1,8}$")) return n;
    return a_kopie_n(A, n, (size_t)(pkt - n));
}
/* Prüfung 677 (P3): einmal je Datenordner alles bis 3 Ebenen einsammeln (ohne die Sammelordner), statt je Ding neu zu lesen.
 * pf = Pfad, nm = Name, oe = Name ohne Endung, ord = 1 Ordner (in einen passenden Ordner wird nicht weiter hineingeschaut) */
typedef struct { sliste pf, nm, oe; int *ord; int n, platz; } dt_alles;
static void dt_lesen(kern *k, const char *basis, const sliste *ausser, int tiefe, dt_alles *al)
{
    if (tiefe > 3) return;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, basis, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l || l->n > 4000) return;
    for (int i = 0; i < l->n; i++) {
        const datei *d = &l->e[i];
        if (!strcmp(d->name, ".") || !strcmp(d->name, "..") || d->ist_link) continue;
        const char *q = VERB(A, basis, "/", d->name);
        if (h_hat(ausser, q)) continue;   /* die Sammelordner selbst: ihre Dinge sind eigene Einträge */
        if (al->n == al->platz) { int np = al->platz ? al->platz * 2 : 64; int *no = a_hole(A, sizeof(int) * (size_t)np); if (al->n) memcpy(no, al->ord, sizeof(int) * (size_t)al->n); al->ord = no; al->platz = np; }
        sl_add(A, &al->pf, q); sl_add(A, &al->nm, d->name); sl_add(A, &al->oe, dt_ohne_endung(k, d->name, !d->ist_ordner)); al->ord[al->n++] = d->ist_ordner ? 1 : 0;
        if (d->ist_ordner) dt_lesen(k, q, ausser, tiefe + 1, al);
    }
}
/* Prüfung 679 (A-1), Prüfung 681 (A-1a/b): die Nummer allein taugt nur bei Kennungen von Spiele-Läden (steam-205100, gog_1207658924,
 * appid_…). Zähler und Datum (slot_100, backup_14122026.zip, save_1765800000) nehmen über die Nummer nichts Fremdes mit - dort zählt nur
 * der ganze Name. Keine führende 0. */
static bool dt_num_tauglich(const char *pr, const char *n)
{
    if (!pr || !n || strlen(n) < 3 || n[0] == '0') return false;
    return h_m(pr, "(?i)^(steam|steamapp|steamid|gog|gogid|appid|itch|itchio)$");
}
/* was im Datenordner genau so heißt wie das Ding (stamm) oder wie seine Nummer (num); in einem passenden Ordner nicht weiter suchen */
static void dt_sammeln(kern *k, const dt_alles *al, const char *stamm, const char *num, sliste *fund)
{
    const char *drin = NULL; size_t dl = 0;
    for (int i = 0; i < al->n; i++) {
        const char *q = al->pf.e[i];
        if (drin && !strncmp(q, drin, dl) && q[dl] == '/') continue;   /* liegt in einem schon gefundenen Ordner - der geht als Ganzes mit */
        const char *n = al->nm.e[i], *o = al->oe.e[i];
        if (!strcmp(n, stamm) || !strcmp(o, stamm) || (num && (!strcmp(n, num) || !strcmp(o, num)))) {
            sl_add(A, fund, q);
            if (al->ord[i]) { drin = q; dl = strlen(q); }
        }
    }
}
static void dt_nicht(kern *k, const char *p, const char *de, const char *en)
{
    kern_melde(k, VERB(A, TP("Datenordner nicht in einzelne Einträge zerlegt (bleibt ein Eintrag): ", "Data folder not split into single entries (stays one entry): "), p, " – ", TP(de, en)));
}
static bool da_ruhig(kern *k, const char *p);
static void datenordner_aufteilen(kern *k, pliste *liste)
{
    pliste neu = {0};
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i];
        pl_add(A, &neu, f);
        if (f->Gesperrt || f->KachelId || f->Kachel || f->SmDatei || (f->Quelle && f->Quelle[0]) || f->PkgArt || f->Teil || f->Kat == 7 || f->Jailbreak
            || f->SammelName || f->RestVon || f->PlSpiel || f->PlSpst || f->KrakenId || f->PfadeBasis.n != 1) continue;
        const char *p = f->PfadeBasis.e[0];
        if (!h_m(p, "^/user/data/[^/]+$") || h_m(p, "(?i)^/user/data/homebrew$") || (f->ToolOrdner && strcmp(f->ToolOrdner, p) != 0)) continue;
        if (!echter_ordner(k, p) || kern_selbstschutz_enthaelt(k, p)) continue;
        if (h_m(p, "(?i)^/user/data/playden$")) continue;   /* Playden hat seine eigene Abstimmung mit seinen Listen (playden_spiele, kern_loeschen.c playden_austragen) */
        dliste *volatile l1 = NULL;
        VERSUCHE { l1 = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l1 = NULL; } ENDE_VERSUCHE;
        if (!l1) continue;
        sliste dinge = {0}, behaelter = {0}, nur_dateien = {0};   /* nur_dateien: Prüfung 678 P3-6 */
        for (int a = 0; a < l1->n; a++) {
            const datei *c = &l1->e[a];
            if (!c->ist_ordner || c->ist_link || !h_m(c->name, WICHTIG_ORDNER_RX)) continue;
            const char *cp = VERB(A, p, "/", c->name);
            dliste *volatile l2 = NULL;
            VERSUCHE { l2 = s_liste(k->S, cp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l2 = NULL; } ENDE_VERSUCHE;
            if (!l2) { dt_nicht(k, cp, "Sammelordner nicht lesbar", "collection folder not readable"); continue; }
            if (l2->n > 600) { dt_nicht(k, cp, "mehr als 600 Dinge im Sammelordner", "more than 600 items in the collection folder"); continue; }
            sliste hier = {0}; bool sauber = true;
            for (int b = 0; b < l2->n; b++) {
                const datei *e = &l2->e[b];
                if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
                if (e->ist_link) { sauber = false; break; }   /* Verknüpfung im Sammelordner: der ganze Sammelordner bleibt beim Eintrag der App */
                sl_add(A, &hier, VERB(A, cp, "/", e->name));
                if (!e->ist_ordner) sl_add(A, &nur_dateien, VERB(A, cp, "/", e->name));
            }
            if (!sauber) { dt_nicht(k, cp, "Verknüpfung im Sammelordner", "link in the collection folder"); continue; }
            if (hier.n == 0) continue;
            sl_add_alle(A, &dinge, &hier); sl_add(A, &behaelter, cp);
        }
        if (dinge.n == 0) continue;
        if (dinge.n > 300) { dt_nicht(k, p, "mehr als 300 Dinge in den Sammelordnern", "more than 300 items in the collection folders"); continue; }
        /* Stufe 2: was dieselbe Kennung trägt */
        sliste *gr = a_hole(A, sizeof(sliste) * (size_t)dinge.n), *gr0 = a_hole(A, sizeof(sliste) * (size_t)dinge.n);
        dt_alles al = {0}; bool gelesen = false;
        for (int d = 0; d < dinge.n; d++) {
            gr[d] = L1(A, dinge.e[d]);
            const char *nm = dt_ohne_endung(k, h_blatt(A, dinge.e[d]), h_hat(&nur_dateien, dinge.e[d]));   /* Prüfung 678 P3-6: Datei ohne Endung */
            htreffer m = h_mt(A, nm, "^([A-Za-z]+)[-_]([0-9]{3,10})$");   /* Prüfung 677: reine Zahlen (2026, 001) sind keine Kennung */
            bool kennung = m.ok || h_m(nm, "^[A-Z]{4}[0-9]{5}$");
            if (!kennung) continue;
            if (!gelesen) { dt_lesen(k, p, &behaelter, 1, &al); gelesen = true; }
            sliste fund = {0};
            dt_sammeln(k, &al, nm, m.ok && dt_num_tauglich(m.gr[1], m.gr[2]) ? m.gr[2] : NULL, &fund);   /* Prüfung 679 (A-1), 681 */
            sl_add_alle(A, &gr[d], &fund);
        }
        for (int d = 0; d < dinge.n; d++) gr0[d] = sl_kopie(A, &gr[d]);   /* Prüfung 677 (P2): mehrdeutig gegen die Gruppen vor dem Streichen */
        bool mehrdeutig = false;   /* Prüfung 678 P3-5: blieb etwas beim Eintrag der App, bleibt der Rest rot */
        for (int d = 0; d < dinge.n; d++)   /* mehrdeutig (gehört zu zwei Dingen): bleibt beim Eintrag der App */
            for (int j = 1; j < gr[d].n; j++) {
                bool zwei = false;
                for (int e = 0; e < dinge.n && !zwei; e++) if (e != d && h_hat(&gr0[e], gr[d].e[j])) zwei = true;
                if (!zwei) continue;
                mehrdeutig = true;
                sliste rest = {0}; for (int q = 0; q < gr[d].n; q++) if (q != j) sl_add(A, &rest, gr[d].e[q]);
                gr[d] = rest; j--;
            }
        sliste pf = sl_kopie(A, &f->PfadeBasis), auf = {0}; int raus = 0; pliste kinder = {0};
        const char *vor = txt_beginnt(f->Text, "   – ") ? "   – " : "";
        for (int d = 0; d < dinge.n; d++) {
            sliste versuch = sl_kopie(A, &pf), auf_d = {0}; bool ok = true;
            for (int j = 0; j < gr[d].n && ok; j++) if (!pfad_ausgliedern(k, &versuch, gr[d].e[j], &auf_d, 0)) ok = false;
            if (!ok) { dt_nicht(k, dinge.e[d], "ließ sich nicht sauber herauslösen", "could not be separated cleanly"); continue; }
            pf = versuch; sl_add_alle(A, &auf, &auf_d); raus++;
            eintrag *g = a_hole(A, sizeof *g); *g = *f;
            g->PfadeBasis = sl_kopie(A, &gr[d]); g->Pfade = sl_kopie(A, &gr[d]); g->Wahl = false;
            g->ToolOrdner = p; g->SammelName = VERB(A, h_blatt(A, p), " – ", dinge.e[d] + strlen(p) + 1);
            g->Text = g->TextBasis = VERB(A, vor, g->SammelName);
            g->WichtigWas = g->WichtigFund = NULL; g->WichtigLeer = false; g->Privat = false; g->AusOrdner = true;
            g->Bytes = 0; g->Dateien = 0; g->Ordner = 0; g->HatGroesse = false; g->Doppelt = (pliste){0};
            g->OhneKachel = false; g->BlockName = NULL;            /* kein eigener Blockkopf */
            if (f->OhneKachel) g->Begleit = f;                     /* steht unter dem Datenordner, wenn der ein Block ohne Kachel ist */
            pl_add(A, &kinder, g);
        }
        if (raus == 0) continue;
        /* bleibt vom Datenordner nichts übrig (alles lag in Sammelordnern), entfällt sein Eintrag - außer er ist Kopf oder Bezug eines
         * anderen Eintrags: dann bleibt alles, wie es war (nichts zerlegen, statt einen Bezug ins Leere zeigen zu lassen) */
        if (pf.n == 0) {
            bool bezug = f->OhneKachel;
            for (int j = 0; j < liste->n && !bezug; j++) { const eintrag *h = liste->e[j]; if (h != f && (h->Begleit == f || h->ToolKachel == f || h->SmKachel == f)) bezug = true; }
            if (bezug) continue;
            neu.n--;   /* f war zuletzt angehängt */
            for (int j = 0; j < kinder.n; j++) pl_add(A, &neu, kinder.e[j]);
            sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
            continue;
        }
        for (int j = 0; j < kinder.n; j++) pl_add(A, &neu, kinder.e[j]);
        f->PfadeBasis = pf; f->Pfade = sl_kopie(A, &pf); f->HatGroesse = false; f->Bytes = 0; f->Dateien = 0; f->Ordner = 0;
        if (!f->ToolOrdner) f->ToolOrdner = p;
        f->RestZerlegt = true;   /* Prüfung 681 (A-1a) */
        if (mehrdeutig) f->RestWichtig = true;   /* Prüfung 678 P3-5 */
        /* Prüfung 792 P2-1: Prospero Horizon legt die Welten weiterer Profile nach splitscreen/profiles/<Name>/saves - sie bleiben im Eintrag der App,
         * also nennt sein Name die Welten weiter (nicht nur "Einstellungen") */
        else if (h_gleich(p, "/user/data/horizon") && da_ruhig(k, VERB(A, p, "/splitscreen/profiles"))) { }
        else if (raus == dinge.n) f->WichtigLeer = true;   /* alle Dinge stehen jetzt für sich - der Eintrag der App heißt nur noch "Einstellungen" */
        sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
    }
    *liste = neu;
}
/* NEU 2.0 (E-3012-03, da_Chris86 30.12.2026 13:47: "dann müssen wir dieses Programm auf jeden Fall für PS5 Cleanup aufnehmen. Für die Erkennung."):
 * ps5-db-restore (github.com/Maleficent-Fee-6131/ps5-db-restore, main() gelesen) sichert app.db und appinfo.db bei jedem Lauf nach
 * /data/ps5upload/dbcopy/backup-dbr-<Zeit> - in den Ordner eines ANDEREN Programms (PS5 Upload). Die Sicherung steckte damit unsichtbar in "ps5upload"
 * und wäre mit ihm weggegangen. Jetzt steht jede Kopie von Sonys App-Datenbank, die bis zwei Ebenen unter /user/data/<Programm> liegt, für sich:
 * rot, nur einzeln (kern_db_sicherung), für jedes Programm gleich. Als Kopie zählt nur ein echter Ordner mit einer echten SQLite-Datei app.db oder
 * appinfo.db darin; nachgesehen wird nur in Unterordnern, deren Name nach einer Kopie aussieht. Der allerletzte Schritt - alles davor bleibt, wie es war;
 * ohne solche Kopie ändert sich nichts. Nur aufteilen, nie etwas dazunehmen. */
#define DB_KOPIE_RX "(?i)(db|datenbank|database|back[-_ ]?up|bak|sicherung|kopie|copy)"
#define DBR_NAME "ps5-db-restore"
#define DBR_ORDNER "/user/data/ps5upload"
static bool db_kopie_drin(kern *k, const char *p)
{
    static const char *const N[] = { "app.db", "appinfo.db" };
    for (int i = 0; i < 2; i++) {
        volatile bool ja = false;
        VERSUCHE { const unsigned char *d = NULL; size_t n = 0; ja = s_kopf(k->S, VERB(A, p, "/", N[i]), 16, &d, &n) && d && n >= 15 && !memcmp(d, "SQLite format 3", 15); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = false; } ENDE_VERSUCHE;
        if (ja) return true;
    }
    return false;
}
static void db_kopien_suchen(kern *k, const char *p, int tiefe, sliste *fund)   /* p = Ordner, tiefe 0 = /user/data/<Programm> */
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    int n = 0;
    for (int i = 0; l && i < l->n; i++) {
        const datei *e = &l->e[i];
        if (!e->ist_ordner || e->ist_link || !strcmp(e->name, ".") || !strcmp(e->name, "..") || (tiefe == 0 && !h_m(e->name, DB_KOPIE_RX))) continue;
        if (++n > 2000) { dt_nicht(k, p, "mehr als 2000 Unterordner - der Rest wurde nicht auf Kopien von Sonys App-Datenbank geprüft", "more than 2000 subfolders - the rest was not checked for copies of Sony's app database"); break; }   /* Prüfung 787 P3 */
        const char *q = VERB(A, p, "/", e->name);
        if (db_kopie_drin(k, q)) sl_add(A, fund, q);
        else if (tiefe == 0) db_kopien_suchen(k, q, 1, fund);
    }
}
static bool ist_dbr_datei(kern *k, const eintrag *e)   /* die Programmdatei ps5_db_restore.elf, egal wo sie liegt */
{
    if (e->Gesperrt || e->Jailbreak || e->ToolKachel || e->Begleit || e->SmDatei || e->PkgArt || e->Kachel || e->KachelId || e->PfadeBasis.n != 1) return false;
    const char *n = e->HochName ? e->HochName : e->RepoName ? e->RepoName : h_m(e->PfadeBasis.e[0], "(?i)\\.(elf|bin)$") ? h_blatt(A, e->PfadeBasis.e[0]) : NULL;
    return n && h_m(n, "(?i)^ps5[-_ ]?db[-_ ]?restore([-_ .@]|$)");
}
static bool unter_ordner(const char *q, const char *o) { size_t l = strlen(o); return !strncmp(q, o, l) && (!q[l] || q[l] == '/'); }
static eintrag *db_teil(kern *k, const eintrag *f, const sliste *pf, const char *name)   /* neuer Eintrag aus f mit den Pfaden pf */
{
    eintrag *g = a_hole(A, sizeof *g); *g = *f;
    g->PfadeBasis = sl_kopie(A, pf); g->Pfade = sl_kopie(A, pf); g->Wahl = false; g->ToolOrdner = NULL; g->SammelName = name; g->AusOrdner = true;
    g->WichtigWas = g->WichtigFund = NULL; g->WichtigLeer = g->RestWichtig = g->RestZerlegt = g->Privat = false;
    g->Bytes = 0; g->Dateien = 0; g->Ordner = 0; g->HatGroesse = false; g->Doppelt = (pliste){0}; g->OhneKachel = false; g->BlockName = NULL;
    return g;
}
static void db_kopien_zeigen(kern *k, pliste *liste)
{
    pliste neu = {0}, dbr = {0};   /* dbr: was von ps5-db-restore stammt - gehört nicht in den Block von PS5 Upload */
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i]; pl_add(A, &neu, f);
        if (f->Gesperrt || f->KachelId || f->Kachel || f->SmDatei || (f->Quelle && f->Quelle[0]) || f->PkgArt || f->Teil || f->Jailbreak || f->PlSpiel || f->PlSpst || f->KrakenId
            || f->HochName || f->RepoName || f->RestVon || (f->Kat != 5 && f->Kat != 6) || f->PfadeBasis.n == 0 || kern_db_sicherung(f)) continue;
        htreffer m = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^(/user/data/([^/]+))$");
        if (!m.ok || h_m(m.gr[2], "(?i)^(homebrew|playden)$")) continue;
        const char *p = m.gr[1], *app = m.gr[2]; bool alle = true;
        for (int j = 0; j < f->PfadeBasis.n; j++) if (!unter_ordner(f->PfadeBasis.e[j], p)) alle = false;
        if (!alle || !echter_ordner(k, p) || kern_selbstschutz_enthaelt(k, p)) continue;
        sliste fund = {0}; db_kopien_suchen(k, p, 0, &fund);
        const bool upl = !strcmp(p, DBR_ORDNER); const int dbr_vor = dbr.n;   /* Prüfung 787 P3: was frühere Einträge schon brachten, zählt hier nicht */
        sliste klein = {0};   /* Protokoll und Spieleliste von ps5-db-restore */
        if (upl) { static const char *const N[] = { DBR_ORDNER "/dbcopy/dbr_last_run.log", DBR_ORDNER "/ps5_db_restore_titles.txt" };
                   for (int j = 0; j < 2; j++) if (da_ruhig(k, N[j])) sl_add(A, &klein, N[j]); }
        if (!fund.n && !klein.n) continue;
        /* erst planen: jede Kopie, die in diesem Eintrag steckt, sauber herauslösen */
        sliste pf = sl_kopie(A, &f->PfadeBasis), auf = {0}; pliste kinder = {0};
        for (int d = 0; d < fund.n; d++) {
            const char *cp = fund.e[d]; bool drin = false;
            for (int j = 0; j < pf.n; j++) if (unter_ordner(cp, pf.e[j])) drin = true;
            if (!drin) continue;
            sliste v = sl_kopie(A, &pf), a2 = {0};
            if (!pfad_ausgliedern(k, &v, cp, &a2, 0)) { dt_nicht(k, cp, "Kopie von Sonys App-Datenbank ließ sich nicht herauslösen", "copy of Sony's app database could not be separated"); continue; }
            pf = v; sl_add_alle(A, &auf, &a2);
            const htreffer z = h_mt(A, cp, "^" DBR_ORDNER "/dbcopy/backup-dbr-([0-9]{9,11})$");
            const char *was = T(" – Sicherung von Sonys App-Datenbank", " – backup of Sony's app database"), *name, *text;
            if (z.ok) {
                time_t t = (time_t)strtoll(z.gr[1], NULL, 10); struct tm tm; char d2[40] = "";
                if (localtime_r(&t, &tm) && tm.tm_year >= 100) strftime(d2, sizeof d2, T(" (%d.%m.%Y, %H:%M)", " (%d/%m/%Y, %H:%M)"), &tm);
                name = VERB(A, DBR_NAME, was, d2);
                text = VERB(A, T("Sicherung von Sonys App-Datenbank, angelegt von ", "Backup of Sony's app database, made by "), DBR_NAME, d2);
            } else {
                name = VERB(A, app, " – ", cp + strlen(p) + 1, was);
                text = VERB(A, T("Sicherung von Sonys App-Datenbank im Ordner ", "Backup of Sony's app database in folder "), app, "/", cp + strlen(p) + 1);
            }
            sliste nur = L1(A, cp); eintrag *g = db_teil(k, f, &nur, name);
            g->DbKopie = z.ok ? DBR_NAME : app;
            g->Text = g->TextBasis = text;
            if (z.ok) pl_add(A, &dbr, g);
            else { if (txt_beginnt(f->Text, "   – ")) g->Text = g->TextBasis = VERB(A, "   – ", text); if (f->OhneKachel) g->Begleit = f; pl_add(A, &kinder, g); }
        }
        sliste kl = {0};
        for (int d = 0; d < klein.n; d++) {
            sliste v = sl_kopie(A, &pf), a2 = {0}; bool drin = false;
            for (int j = 0; j < pf.n; j++) if (unter_ordner(klein.e[d], pf.e[j])) drin = true;
            if (!drin || !pfad_ausgliedern(k, &v, klein.e[d], &a2, 0)) continue;
            pf = v; sl_add_alle(A, &auf, &a2); sl_add(A, &kl, klein.e[d]);
        }
        if (kl.n) {
            eintrag *g = db_teil(k, f, &kl, VERB(A, DBR_NAME, T(" – Protokoll und Spieleliste", " – log and game list")));
            g->Text = g->TextBasis = g->SammelName; pl_add(A, &dbr, g);
        }
        if (!kinder.n && dbr.n == dbr_vor) continue;
        if (pf.n == 0) {   /* nichts übrig: der Eintrag entfällt - außer ein anderer hängt daran (wie datenordner_aufteilen) */
            bool bezug = f->OhneKachel;
            for (int j = 0; j < liste->n && !bezug; j++) { const eintrag *h = liste->e[j]; if (h != f && (h->Begleit == f || h->ToolKachel == f || h->SmKachel == f)) bezug = true; }
            if (bezug) { dt_nicht(k, p, "nur Kopien von Sonys App-Datenbank darin", "only copies of Sony's app database in it"); dbr.n = dbr_vor; continue; }
            neu.n--;
        } else {
            f->PfadeBasis = pf; f->Pfade = sl_kopie(A, &pf); f->HatGroesse = false; f->Bytes = 0; f->Dateien = 0; f->Ordner = 0;
            if (!f->ToolOrdner) f->ToolOrdner = p;
            f->RestZerlegt = true;
        }
        for (int j = 0; j < kinder.n; j++) pl_add(A, &neu, kinder.e[j]);
        sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
    }
    if (dbr.n) {   /* ein Block "ps5-db-restore": seine Programmdatei, sonst der erste Eintrag - nur Anzeige, jede Zeile behält ihren Haken */
        eintrag *h = NULL;
        for (int i = 0; i < neu.n && !h; i++) if (ist_dbr_datei(k, neu.e[i])) h = neu.e[i];
        pliste fertig = {0}; int nach = -1;
        for (int j = 0; j < dbr.n; j++) { eintrag *g = dbr.e[j]; g->ToolKachel = g->Begleit = NULL; g->Kat = 6; g->KatHer = 0; g->BlockName = DBR_NAME; }   /* BlockName: Titel der Kachel, auch wenn die Programmdatei beim Payload Manager steht */
        if (!h) {
            h = dbr.e[0];
            for (int i = 0; i < neu.n; i++) { const eintrag *w = neu.e[i]; if (w->Kat == 6 && w->Ort == h->Ort) nach = i; }   /* ans Ende der Apps auf diesem Speicher */
        } else for (int i = 0; i < neu.n; i++) { const eintrag *w = neu.e[i]; for (int t = 0; t < 8 && w && w != h; t++) w = w->Begleit; if (w == h) nach = i; }
        if (!h->OhneKachel) { h->OhneKachel = true; h->BlockName = DBR_NAME; if (h->Kat != 6) { if (!h->KatHer) h->KatHer = h->Kat; h->Kat = 6; } }
        for (int j = 0; j < dbr.n; j++) { eintrag *g = dbr.e[j]; if (g != h) { g->Begleit = h; g->Text = VERB(A, "   – ", g->Text); g->TextBasis = VERB(A, "   – ", g->TextBasis); } }
        if (nach < 0) for (int j = 0; j < dbr.n; j++) pl_add(A, &fertig, dbr.e[j]);
        for (int i = 0; i < neu.n; i++) { pl_add(A, &fertig, neu.e[i]); if (i == nach) for (int j = 0; j < dbr.n; j++) pl_add(A, &fertig, dbr.e[j]); }
        neu = fertig;
    }
    *liste = neu;
}
/* NEU 2.0 (Test .24 25.12.2026, Nachbau der echten Mitschnitte): gibt es p? Fehlt ein Ordner darüber oder ist er nicht lesbar, bricht
 * das die Suche nicht ab (wie beim Galerie-Ordner, 1.6) - für die neuen Begleitdateien, die nicht jede Konsole hat */
static bool da_ruhig(kern *k, const char *p)
{
    volatile bool da = false;
    VERSUCHE { da = s_existiert(k->S, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
    return da;
}
