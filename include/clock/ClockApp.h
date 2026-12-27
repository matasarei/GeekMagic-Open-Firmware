// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * GeekMagic Open Firmware
 * Copyright (C) 2026 Times-Z
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef CLOCK_APP_H
#define CLOCK_APP_H

#include <Arduino.h>

#include "clock/ClockData.h"

/**
 * @brief The clock face: keeps the weather fresh and draws the scene, 20 frames a second.
 *
 * At night both the colours and the backlight get darker. The New Year fireworks are never dimmed.
 */
class ClockApp {
   public:
    /** What Demo mode can show, in the order of the list on the page */
    enum Demo { DEMO_OFF = -1, DEMO_MATRIX, DEMO_FIRE, DEMO_PLANET, DEMO_LIFE, DEMO_AURORA, DEMO_LAVA, DEMO_GALAXY, DEMO_COUNT };

    struct Status {
        bool hasWeather;
        Weather weather;
        uint32_t weatherAge;   // seconds
        const char* problem;   // empty while the weather works
        Demo demo;
        uint32_t frameMicros;  // slowest frame of the last ten seconds
    };

    static void begin();
    static void loop();

    /** Leave the screen to somebody else for a while, then draw everything again. */
    static void pause(uint32_t ms);

    /**
     * Show a scene for 20 seconds with this backlight and warmth, and at night with this level. The scene "now" keeps the real weather and lasts
     * 8 seconds, to try a brightness. `hertz` is the switching speed of the
     * backlight, to compare them on a real clock. Returns false if there is no such scene.
     */
    static bool preview(const String& name, bool night, uint8_t nightLevel, uint8_t backlight,
                        uint8_t warmth, uint32_t hertz);

    /** Fill the screen with a demo until DEMO_OFF or a restart. */
    static void setDemo(Demo wanted);

    /** Show one photo for ten seconds, over everything else. */
    static void showPhoto(int number);

    /** Begin with a photo now, so that a change of the photo settings can be seen at once. */
    static void startPhotos();

    static const ClockSettings& settings();
    static bool saveSettings(const ClockSettings& changed);
    static Status status();
};

#endif  // CLOCK_APP_H
