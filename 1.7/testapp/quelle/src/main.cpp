/*
 * PS5 Cleanup 1.4 - Test-App "echte App" (nur Anzeige, ändert nichts an der PS5)
 * Copyright (C) 2026 da_Chris86 - GPL-3.0-or-later
 * Aufgebaut auf ps5-native-app-boilerplate (BlackBearReloaded, GPL-3.0-or-later), Zeichnen und Rahmen von dort.
 * Zweck (da_Chris86 22.11.2026): prüfen, ob eine echte App mit eigener Kachel ohne Browser startet, im Wechsler mit Namen und
 * Symbol steht und über Home + Kachel wieder nach vorne kommt. Die Schrift des Bausatzes kennt nur Großbuchstaben.
 */
#include "demo_renderer.hpp"

namespace
{
void draw_scene(ps5::demo::Canvas &canvas) noexcept
{
    using ps5::demo::Color;
    canvas.clear(Color::background);
    canvas.text(120, 110, "PS5 CLEANUP 1.4", 12, Color::white);
    canvas.text(120, 260, "TEST: ECHTE APP OHNE BROWSER", 6, Color::cyan);
    canvas.rectangle(120, 350, 1680, 8, Color::white);
    canvas.text(120, 430, "1  PS-TASTE: STEHT HIER PS5 CLEANUP TEST MIT SYMBOL?", 4, Color::white);
    canvas.text(120, 500, "2  HOME, DANN DIE KACHEL: KOMMT DIESE SEITE ZURUECK?", 4, Color::white);
    canvas.text(120, 570, "3  APP SCHLIESSEN, KACHEL NOCHMAL: STARTET SIE WIEDER?", 4, Color::white);
    canvas.text(120, 700, "DIESE TEST-APP AENDERT NICHTS AN DER PS5.", 4, Color::yellow);
}
} // namespace

int main()
{
    ps5::demo::run(draw_scene, "PS5 CLEANUP TEST");
}
