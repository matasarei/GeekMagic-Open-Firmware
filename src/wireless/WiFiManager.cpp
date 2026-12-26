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

#include <ArduinoJson.h>
#include <Logger.h>

#include "wireless/WiFiManager.h"
#include "display/DisplayManager.h"

static constexpr int LOADING_BAR_TEXT_X = 20;
static constexpr int LOADING_BAR_TEXT_Y = 60;
static constexpr int LOADING_BAR_Y = 110;
static constexpr int LOADING_DELAY_MS = 1000;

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

void WiFiManager::scanNetworks(JsonArray& out) {
    Logger::info("Scanning WiFi networks...", "WiFiManager");

    int8_t networks = WiFi.scanNetworks();

    Logger::info(String("Found networks: " + String(networks)).c_str(), "WiFiManager");

    for (int i = 0; i < networks; ++i) {
        JsonObject obj = out.add<JsonObject>();

        auto rssiVal = static_cast<int>(WiFi.RSSI(i));

        obj["ssid"] = WiFi.SSID(i);                             // NOLINT(readability-misplaced-array-index)
        obj["rssi"] = rssiVal;                                  // NOLINT(readability-misplaced-array-index)
        obj["enc"] = static_cast<int>(WiFi.encryptionType(i));  // NOLINT(readability-misplaced-array-index)
    }
}

auto WiFiManager::connectToNetwork(const char* ssid, const char* pass, uint32_t timeoutMs) -> bool {
    Logger::info(String("Connecting to " + String(ssid)).c_str(), "WiFiManager");

    constexpr int total_steps = 2;
    int step = 0;

    DisplayManager::clearScreen();
    DisplayManager::drawTextWrapped(LOADING_BAR_TEXT_X, LOADING_BAR_TEXT_Y, "Wifi connecting...", 2, LCD_WHITE,
                                    LCD_BLACK, true);
    DisplayManager::drawLoadingBar(static_cast<float>(step) / static_cast<float>(total_steps), LOADING_BAR_Y);

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, pass);

    uint32_t start = millis();

    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
        delay(CONNECTION_DELAY_MS);
        DisplayManager::drawLoadingBar(static_cast<float>(step) / static_cast<float>(total_steps), LOADING_BAR_Y);
    }

    step++;

    if (WiFi.status() == WL_CONNECTED) {
        _apMode = false;

        Logger::info(String("Connected: " + WiFi.localIP().toString()).c_str(), "WiFiManager");
        DisplayManager::drawTextWrapped(LOADING_BAR_TEXT_X, LOADING_BAR_TEXT_Y, "Connected !", 2, LCD_WHITE, LCD_BLACK,
                                        true);
        DisplayManager::drawTextWrapped(LOADING_BAR_TEXT_X, LOADING_BAR_TEXT_Y + ONE_LINE_SPACE,
                                        "IP: " + WiFi.localIP().toString(), 2, LCD_WHITE, LCD_BLACK, true);

        DisplayManager::drawLoadingBar(1.0F, LOADING_BAR_Y);

        return true;
    }

    DisplayManager::drawTextWrapped(LOADING_BAR_TEXT_X, LOADING_BAR_TEXT_Y, "Failed to connect!", 2, LCD_WHITE,
                                    LCD_BLACK, true);
    Logger::warn("Failed to connect to WiFi", "WiFiManager");

    DisplayManager::drawLoadingBar(1.0F, LOADING_BAR_Y);

    startAccessPointMode();

    return false;
}

auto WiFiManager::isConnected() -> bool { return WiFi.status() == WL_CONNECTED; }

auto WiFiManager::getConnectedSSID() -> String { return WiFi.SSID(); }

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
