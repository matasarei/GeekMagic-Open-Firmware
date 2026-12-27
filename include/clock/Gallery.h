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
#ifndef GALLERY_H
#define GALLERY_H

#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <photo.h>

/**
 * @brief The user's photos: files of 240 x 240 pixels in /photos, named by their number.
 *
 * The page makes the pictures small before it sends them, so the clock only checks and keeps them.
 */
class Gallery {
   public:
    static constexpr int MOST = 128;

    static void begin();
    static int count();

    /** A random photo. Each one is shown once before the first one comes again. -1 if there are none. */
    static int next();

    /** Unpack a photo and send it to the screen. `memory` is only used during the call. */
    static bool draw(int number, Photo& memory, uint8_t level);

    static void registerRoutes(ESP8266WebServer& server);
};

#endif  // GALLERY_H
