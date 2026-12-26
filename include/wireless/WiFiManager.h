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

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <ESP8266WiFi.h>
#include <Arduino.h>
#include <ArduinoJson.h>

class WiFiManager {
   public:
    WiFiManager(const char* staSsid, const char* staPass, const char* apSsid, const char* apPass);
    void begin();
    bool startStationMode();
    bool startAccessPointMode();
    bool isApMode() const;
    IPAddress getIP() const;
    static void scanNetworks(JsonArray& out);
    bool connectToNetwork(const char* ssid, const char* pass, uint32_t timeoutMs = 10000);
    static bool isConnected();

    /** Bring a lost connection back. Call it often. */
    void loop();

    /** How often the connection was lost since the start, and the SDK's reason for the last time. */
    static uint32_t dropCount();
    static int lastDropReason();
    /** Why the clock is not on the home network, empty when it is. */
    const char* problem() const;
    static String getConnectedSSID();

   private:
    const char* _staSsid;
    const char* _staPass;
    const char* _apSsid;
    const char* _apPass;
    bool _apMode = false;
    const char* _problem = "";
    WiFiEventHandler _onDrop;
    uint32_t _lastSeenMs = 0;
    uint32_t _lastTryMs = 0;
};

#endif  // WIFI_MANAGER_H
