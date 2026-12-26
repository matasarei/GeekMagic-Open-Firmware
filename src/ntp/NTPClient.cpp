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

#include "ntp/NTPClient.h"
#include <ctime>
#include <coredecls.h>
#include <Logger.h>
#include <wireless/WiFiManager.h>
#include "config/ConfigManager.h"

extern ConfigManager configManager;

static constexpr const char* TAG = "NTPClient";

/**
 * @brief Default NTP server
 */
static constexpr const char* DEFAULT_NTP_SERVER1 = "pool.ntp.org";

/**
 * @brief miliseconds per second
 */
static constexpr unsigned long MILLIS_PER_SECOND = 1000UL;

NTPClient::NTPClient() = default;

/**
 * @brief Initialize the NTP client
 * @param syncIntervalSeconds Sync interval in seconds (default: 6 hours)
 * @param maxRetries Maximum number of retries on failure (default: 3)
 *
 * @return void
 */
void NTPClient::begin(uint32_t syncIntervalSeconds, uint8_t maxRetries) {
    _syncIntervalSeconds = syncIntervalSeconds;
    _maxRetries = maxRetries;
    _lastStatus = "not started";
    _nextSyncAttemptMs = millis();

    Logger::info("NTP client initialized", TAG);
}

/**
 * @brief Main loop to handle periodic NTP sync
 *
 * @return void
 */
void NTPClient::loop() {
    if (!WiFiManager::isConnected()) {
        _lastStatus = "network unavailable";
        return;
    }

    unsigned long nowMs = millis();
    if (nowMs >= _nextSyncAttemptMs) {
        performSync();
        _nextSyncAttemptMs = nowMs + (_syncIntervalSeconds * MILLIS_PER_SECOND);
    }
}

/**
 * @brief Trigger an immediate NTP sync
 *
 * @return true if sync was successful false otherwise
 */
auto NTPClient::syncNow() -> bool {
    if (!WiFiManager::isConnected()) {
        _lastStatus = "network unavailable";
        _lastOk = false;

        Logger::warn("Manual NTP sync requested but network is unavailable", TAG);

        return false;
    }

    performSync();

    return _lastOk;
}

/**
 * @brief Ask the time servers, without waiting for the answer
 *
 * The SNTP service keeps running and asks again every hour. It used to be stopped as soon as the clock had any time,
 * so every sync after the first one ended before the answer came and the clock drifted.
 */
void NTPClient::performSync() {
    const char* srv = configManager.getNtpServer();

    settimeofday_cb([this]() {
        _lastSync = time(nullptr);
        _lastOk = true;
        _lastStatus = "synced";
    });

    if (srv != nullptr && srv[0] != '\0') {
        configTime(0, 0, srv, DEFAULT_NTP_SERVER1);
    } else {
        configTime(0, 0, DEFAULT_NTP_SERVER1);
    }
}

/**
 * @brief Check if the last sync was successful
 *
 * @return true if last sync was successful or false otherwise
 */
auto NTPClient::lastSyncOk() const -> bool { return _lastOk; }

/**
 * @brief Get the time of the last successful sync
 *
 * @return time_t of the last sync
 */
auto NTPClient::lastSyncTime() const -> time_t { return _lastSync; }

/**
 * @brief Get the last sync status message
 *
 * @return String containing the last status
 */
auto NTPClient::lastStatus() const -> String { return _lastStatus; }
