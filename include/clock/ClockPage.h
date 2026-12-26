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

#ifndef CLOCK_PAGE_H
#define CLOCK_PAGE_H

#include <ESP8266WebServer.h>

/**
 * @brief Settings page of the clock. The city search runs in the browser, which saves memory on the clock.
 */
class ClockPage {
   public:
    /**
     * @param server Web server to add the routes to
     * @param atRoot Also answer on "/"
     */
    static void registerRoutes(ESP8266WebServer& server, bool atRoot);
};

#endif  // CLOCK_PAGE_H
