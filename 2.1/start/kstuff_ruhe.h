/* NEU 2.0 (F-021, Prüfung 757 B3): so viele Sekunden nach dem Start von kstuff öffnet PS5 Cleanup keine App (sonst Absturz der Konsole).
 * Gemeinsam für den Startteil (ps5cleanup.c) und den Hintergrund (app/plattform_ps5.c plattform_app_oeffnen). */
#ifndef KSTUFF_RUHE_H
#define KSTUFF_RUHE_H
#ifndef KSTUFF_RUHE_S
#define KSTUFF_RUHE_S 20      /* seit 1.9 (.102, 18.12.2026) */
#endif
#ifndef KSTUFF_RUHE_14_S
#define KSTUFF_RUHE_14_S 55   /* ab Firmware 14.00: dreimal gemessen 51,5-51,8 s (.43, 14.23, Kstuff-NG 1.06) */
#endif
#endif
