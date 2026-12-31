/* NEU 1.9 (Sprachdurchlauf 22.12.2026, Sichtprüfung der Fernseh-Bilder): Polnisch und Russisch haben nach Zahlen drei Formen
 * (pl: 1 plik / 2 pliki / 5 plików; ru: 1 файл / 2 файла / 5 файлов, dazu 21 файл). Die Übersetzungen kennen nur Einzahl und Mehrzahl
 * (Genitiv Plural) - darum stand "2 bajtów", "3 pozycji", "21 записей". Nur für die Anzeige (Fernseher, TV-App, Browser): steht direkt
 * hinter einer Zahl eines der Wörter unten, bekommt es die Form, die zur Zahl passt. Nach Präpositionen mit Genitiv ("z 3 pozycji",
 * "из 3 записей") bleibt der Genitiv - dort ist er richtig. Dezimalzahlen ("2,5") bleiben unverändert. Protokoll und Pfade gehen hier nicht durch. */
typedef struct { const char *gpl, *wenig, *eins; } mz_wort;
static const mz_wort MZ_PL[] = {
    { "pozycji", "pozycje", "pozycja" }, { "plików", "pliki", "plik" }, { "bajtów", "bajty", "bajt" }, { "gier", "gry", "gra" },
    { "kafelków", "kafelki", "kafelek" }, { "wierszy", "wiersze", "wiersz" }, { "błędów", "błędy", "błąd" }, { "kroków", "kroki", "krok" },
    { "tytułów", "tytuły", "tytuł" }, { "części", "części", "część" }, { "folderów", "foldery", "folder" }, { "elementów", "elementy", "element" },
    { "aplikacji", "aplikacje", "aplikacja" }, { "zapisów", "zapisy", "zapis" }, { "trofeów", "trofea", "trofeum" }, { "dysków", "dyski", "dysk" },
    { "programów", "programy", "program" }, { "wpisów", "wpisy", "wpis" }, { "minut", "minuty", "minuta" }, { "sekund", "sekundy", "sekunda" },
    { "godzin", "godziny", "godzina" }, { "dni", "dni", "dzień" }, { "pobrań", "pobrania", "pobranie" }, { "języków", "języki", "język" },
    { NULL, NULL, NULL } };
static const mz_wort MZ_RU[] = {
    { "записей", "записи", "запись" }, { "файлов", "файла", "файл" }, { "частей", "части", "часть" }, { "шагов", "шага", "шаг" },
    { "ошибок", "ошибки", "ошибка" }, { "строк", "строки", "строка" }, { "игр", "игры", "игра" }, { "плиток", "плитки", "плитка" },
    { "байт", "байта", "байт" }, { "названий", "названия", "название" }, { "папок", "папки", "папка" }, { "элементов", "элемента", "элемент" },
    { "приложений", "приложения", "приложение" }, { "сохранений", "сохранения", "сохранение" }, { "трофеев", "трофея", "трофей" },
    { "минут", "минуты", "минута" }, { "секунд", "секунды", "секунда" }, { "часов", "часа", "час" }, { "дней", "дня", "день" },
    { "дисков", "диска", "диск" }, { "программ", "программы", "программа" }, { "загрузок", "загрузки", "загрузка" }, { "языков", "языка", "язык" },
    { NULL, NULL, NULL } };
static const char *const MZ_VOR_PL[] = { "z", "Z", "ze", "Ze", "od", "Od", "do", "Do", "bez", "Bez", "dla", "Dla", "spośród", "Spośród", "około", "Około", "u", "U", "według", "Według", NULL };
static const char *const MZ_VOR_RU[] = { "из", "Из", "с", "С", "со", "Со", "от", "От", "до", "До", "для", "Для", "без", "Без", "около", "Около", "у", "У", "из-за", "Из-за", NULL };
static bool mz_ziffer(char c) { return c >= '0' && c <= '9'; }
/* Leerzeichen zwischen Zahl und Wort bzw. Tausender-Trenner: ' ', U+00A0, U+202F - Länge in Byte, sonst 0 */
static int mz_leer(const char *p) { if (*p == ' ') return 1; if ((unsigned char)p[0] == 0xC2 && (unsigned char)p[1] == 0xA0) return 2; if ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x80 && (unsigned char)p[2] == 0xAF) return 3; return 0; }
static bool mz_wortende(const char *p) { unsigned char c = (unsigned char)*p; return !c || (c < 0x80 && !((c | 32) >= 'a' && (c | 32) <= 'z') && !mz_ziffer((char)c) && c != '-'); }
static const char *mz_anzeige(const char *t, char *puf, size_t n)
{
    if (!t || (SP_SPRACHE != SP_PL && SP_SPRACHE != SP_RU)) return t;
    const char *d = t; while (*d && !mz_ziffer(*d)) d++;
    if (!*d) return t;
    const mz_wort *tab = SP_SPRACHE == SP_PL ? MZ_PL : MZ_RU;
    const char *const *vor = SP_SPRACHE == SP_PL ? MZ_VOR_PL : MZ_VOR_RU;
    size_t o = 0; bool anders = false; const char *p = t;
    while (*p) {
        if (mz_ziffer(*p) && (p == t || (!mz_ziffer(p[-1]) && p[-1] != ',' && p[-1] != '.' && !((p[-1] | 32) >= 'a' && (p[-1] | 32) <= 'z')))) {
            const char *z = p; long long v = 0;
            while (mz_ziffer(*z)) { if (v < 1000000000000LL) v = v * 10 + (*z - '0'); z++; }
            for (;;) {   /* Tausender-Gruppen "46 000" */
                int l = mz_leer(z);
                if (l && mz_ziffer(z[l]) && mz_ziffer(z[l + 1]) && mz_ziffer(z[l + 2]) && !mz_ziffer(z[l + 3])) {
                    const char *g = z + l; for (int i = 0; i < 3; i++) { if (v < 1000000000000LL) v = v * 10 + (g[i] - '0'); } z = g + 3;
                } else break;
            }
            bool dez = (*z == ',' || *z == '.') && mz_ziffer(z[1]);
            int l = dez ? 0 : mz_leer(z);
            const mz_wort *w = NULL;
            if (l) for (const mz_wort *q = tab; q->gpl; q++) { size_t wl = strlen(q->gpl); if (!strncmp(z + l, q->gpl, wl) && mz_wortende(z + l + wl)) { w = q; break; } }
            if (w) {   /* Präposition davor? */
                const char *e = p; while (e > t && e[-1] == ' ') e--;
                const char *a = e; while (a > t && a[-1] != ' ' && a[-1] != '(' && a[-1] != '\n') a--;
                for (int i = 0; vor[i]; i++) if ((size_t)(e - a) == strlen(vor[i]) && !strncmp(a, vor[i], (size_t)(e - a))) { w = NULL; break; }
            }
            const char *neu = NULL;
            if (w) {
                long long z10 = v % 10, z100 = v % 100;
                bool wenig = z10 >= 2 && z10 <= 4 && !(z100 >= 12 && z100 <= 14);
                if (SP_SPRACHE == SP_PL) neu = v == 1 ? w->eins : wenig ? w->wenig : NULL;
                else neu = z10 == 1 && z100 != 11 ? w->eins : wenig ? w->wenig : NULL;
                if (neu && !strcmp(neu, w->gpl)) neu = NULL;
            }
            size_t zl = (size_t)(z - p) + (size_t)l;   /* Zahl samt Leerzeichen unverändert übernehmen */
            if (o + zl >= n) return t;
            memcpy(puf + o, p, zl); o += zl; p += zl;
            if (neu) { size_t nl = strlen(neu); if (o + nl >= n) return t; memcpy(puf + o, neu, nl); o += nl; p += strlen(w->gpl); anders = true; }
            continue;
        }
        if (o + 1 >= n) return t;
        puf[o++] = *p++;
    }
    if (!anders) return t;
    puf[o] = 0;
    return puf;
}
