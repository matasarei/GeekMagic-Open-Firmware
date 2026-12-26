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

#ifndef UPDATE_PAGE_H
#define UPDATE_PAGE_H

#include <ESP8266WebServer.h>

/**
 * @brief Wi-Fi setup and firmware update page.
 *
 * It lives in the program, not in the file system, so it works with the stock files in place, with an empty file
 * system and in rescue mode.
 */
class UpdatePage {
   public:
    /**
     * @param server Web server to add the routes to
     * @param atRoot Also answer on "/"
     */
    static void registerRoutes(ESP8266WebServer& server, bool atRoot);

    /**
     * False for requests from other websites, and without the API token once one is set. Rescue mode asks for no
     * token: its network has a password.
     */
    static bool allowed(ESP8266WebServer& server);

    /** Answer a request that is not allowed. */
    static void refuse(ESP8266WebServer& server);

    static void handleUpload(ESP8266WebServer& server);
    static void handleUploadDone(ESP8266WebServer& server);
};

#endif  // UPDATE_PAGE_H
