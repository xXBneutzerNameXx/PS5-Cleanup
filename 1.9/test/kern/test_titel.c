/* PS5 Cleanup - Test Titelvergleich (NEU 1.9, Prüfung 716 P3-5/P3-8): Namen aus Sonys Liste und aus der Kachel gelten als gleich,
 * wenn sie sich nur in Groß/klein, Leerzeichen und Zeichen wie ™ ® © : - unterscheiden. Nicht-lateinische Zeichen zählen mit.
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *   test_titel
 */
#include "../../kern/kern.h"
#include <stdio.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }

int main(void)
{
    pruefe(kern_titel_gleich("GTA V", "gta v"), "GTA V = gta v (Groß/klein)");
    pruefe(kern_titel_gleich("F1® 24", "F1 24"), "F1® 24 = F1 24 (®)");
    pruefe(kern_titel_gleich("DRIVECLUB™", "DRIVECLUB"), "DRIVECLUB™ = DRIVECLUB (™)");
    pruefe(kern_titel_gleich("Marvel's Spider-Man: Miles Morales", "Marvels Spider Man Miles Morales"), "Satzzeichen zählen nicht");
    pruefe(!kern_titel_gleich("GTA V", "GTA IV"), "GTA V != GTA IV");
    pruefe(!kern_titel_gleich("F1 24", "F1 23"), "F1 24 != F1 23");
    pruefe(!kern_titel_gleich("信長の野望・大志 with パワーアップキット", "信長の野望・新生 with パワーアップキット"),
           "japanisch mit gleichem lateinischem Teil: verschieden (716 P3-5)");
    pruefe(kern_titel_gleich("信長の野望・大志 with パワーアップキット", "信長の野望・大志 with パワーアップキット"), "japanisch genau gleich");
    pruefe(kern_titel_gleich("信長の野望・大志 With パワーアップキット™", "信長の野望・大志 with パワーアップキット"), "japanisch mit ™ und Groß/klein");
    pruefe(!kern_titel_gleich("Ведьмак 3", "Ведьмак 2"), "kyrillisch: verschieden");
    pruefe(kern_titel_gleich("Ведьмак 3", "Ведьмак 3"), "kyrillisch: gleich");
    pruefe(!kern_titel_gleich("متاهة", "قصة"), "arabisch: verschieden");
    pruefe(!kern_titel_gleich("-", "™"), "nur Zeichen: nur bei genau gleichem Text");
    pruefe(kern_titel_gleich("-", "-"), "nur Zeichen, genau gleich");
    pruefe(!kern_titel_gleich("", "A"), "leer gegen Name");
    pruefe(kern_titel_gleich("Marvel’s Spider-Man", "Marvel's Spider-Man"), "typografischer Apostroph (Prüfung 717 P3-5)");
    pruefe(kern_titel_gleich("Ratchet & Clank – Rift Apart", "Ratchet & Clank - Rift Apart"), "Gedankenstrich gegen Bindestrich");
    pruefe(kern_titel_gleich("ペルソナ５：ザ・ロイヤル", "ペルソナ５ ザロイヤル"), "breiter Doppelpunkt, ・ und Leerzeichen");
    pruefe(kern_titel_gleich("ＦＦ　VII", "ＦＦ VII"), "Ideogramm-Leerzeichen");
    pruefe(!kern_titel_gleich("ペルソナ５", "ペルソナ４"), "breite Ziffern zählen weiter");
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
