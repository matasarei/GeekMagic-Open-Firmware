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

#include <Logger.h>

#include "wireless/WiFiManager.h"

/**
 * @brief Maximum number of attempts to connect to a wifi network
 */
static constexpr int MAX_CONNECTION_ATTEMPTS = 60;

/**
 * @brief Delay in milliseconds between wifi connection attempts
 */
static constexpr uint32_t CONNECTION_DELAY_MS = 500;

/**
 * @brief How long the SDK may try to reconnect by itself, and when only a restart is left
 */
static constexpr uint32_t RECONNECT_EVERY_MS = 20000;
static constexpr uint32_t RESTART_AFTER_MS = 600000;

static uint32_t drops = 0;
static int dropReason = 0;

/**
 * @brief WifiManager constructor
 *
 * @param staSsid The SSID for the WiFi station mode
 * @param staPass The password for the WiFi station mode
 * @param apSsid The SSID for the WiFi access point mode
 * @param apPass The password for the WiFi access point mode
 */
WiFiManager::WiFiManager(const char* staSsid, const char* staPass, const char* apSsid, const char* apPass)
    : _staSsid(staSsid), _staPass(staPass), _apSsid(apSsid), _apPass(apPass) {}

auto WiFiManager::begin() -> void {
    if (!startStationMode()) {
        startAccessPointMode();
    }

    Logger::info("Wifi active", "WiFiManager");
    Logger::info(String("Mode : " + String(_apMode ? "AP" : "STA")).c_str(), "WiFiManager");
    Logger::info(String("SSID : " + String(_apMode ? _apSsid : _staSsid)).c_str(), "WiFiManager");
    Logger::info(String("IP   : " + getIP().toString()).c_str(), "WiFiManager");
}

/**
 * @brief Attempts to connect the device to a WiFi network in station mode
 *
 * @return true if the device successfully connects to the WiFi network false otherwise
 */
auto WiFiManager::startStationMode() -> bool {
    WiFi.mode(WIFI_STA);
    // The default sleep turns the radio off between router beacons. The clock is busy drawing and misses its wake-ups,
    // so it stops answering and falls off the network. It has mains power and does not need to save any.
    WiFi.setSleepMode(WIFI_NONE_SLEEP);
    WiFi.setAutoReconnect(true);
    _onDrop = WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected& event) {
        dropReason = event.reason;
    });
    if (_staSsid[0] == '\0' && WiFi.SSID().isEmpty()) {
        _problem = "Wi-Fi is not set up yet";
        return false;
    }
    if (_staSsid[0] != '\0') {
        WiFi.begin(_staSsid, _staPass);
    } else {
        WiFi.begin();  // the chip may still remember the network the stock firmware used
    }
    int attempts = 0;

    Logger::info("Connecting to WiFi...", "WiFiManager");

    while (WiFi.status() != WL_CONNECTED && attempts < MAX_CONNECTION_ATTEMPTS) {
        delay(CONNECTION_DELAY_MS);
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        _apMode = false;
        _problem = "";
        return true;
    }

    switch (WiFi.status()) {
        case WL_NO_SSID_AVAIL:
            _problem = "Wi-Fi network not found";
            break;
        case WL_WRONG_PASSWORD:
            _problem = "Wrong Wi-Fi password";
            break;
        default:
            _problem = "The router did not answer";
    }
    Logger::warn(_problem, "WiFiManager");

    return false;
}

void WiFiManager::loop() {
    static bool wasConnected = false;
    const uint32_t now = millis();

    if (_apMode) {
        return;
    }
    if (isConnected()) {
        wasConnected = true;
        _lastSeenMs = now;
        _lastTryMs = now;
        return;
    }
    if (wasConnected) {
        wasConnected = false;
        drops++;
        Logger::warn(("Wi-Fi lost, reason " + String(dropReason)).c_str(), "WiFiManager");
    }
    if (now - _lastSeenMs >= RESTART_AFTER_MS) {
        ESP.restart();  // NOLINT(readability-static-accessed-through-instance)
    }
    if (now - _lastTryMs >= RECONNECT_EVERY_MS) {
        _lastTryMs = now;
        WiFi.disconnect(false);
        if (_staSsid[0] != '\0') {
            WiFi.begin(_staSsid, _staPass);
        } else {
            WiFi.begin();
        }
    }
}

auto WiFiManager::dropCount() -> uint32_t { return drops; }

auto WiFiManager::lastDropReason() -> int { return dropReason; }

auto WiFiManager::problem() const -> const char* { return _problem; }

auto WiFiManager::isConnected() -> bool { return WiFi.status() == WL_CONNECTED; }

/**
 * @brief Starts the WiFi Access Point (AP) mode
 *
 * @return true Always returns true to indicate the AP mode was started
 */
auto WiFiManager::startAccessPointMode() -> bool {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(_apSsid, _apPass);

    _apMode = true;

    return true;
}

auto WiFiManager::isApMode() const -> bool { return _apMode; }

auto WiFiManager::getIP() const -> IPAddress { return _apMode ? WiFi.softAPIP() : WiFi.localIP(); }
