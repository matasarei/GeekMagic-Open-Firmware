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

#include "clock/ClockPage.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "clock/ClockApp.h"
#include "clock/Gallery.h"
#include "clock/settings_page.h"
#include "display/DisplayManager.h"
#include "project_version.h"
#include "update/UpdatePage.h"
#include "wireless/WiFiManager.h"

static constexpr int HTTP_OK = 200;
static constexpr int HTTP_BAD = 400;
static constexpr int HTTP_FAILED = 500;

static auto locked(ESP8266WebServer& server) -> bool {
    if (UpdatePage::allowed(server)) {
        return false;
    }
    UpdatePage::refuse(server);

    return true;
}

static void sendStatus(ESP8266WebServer& server) {
    if (locked(server)) {
        return;
    }

    const ClockSettings& s = ClockApp::settings();
    const ClockApp::Status now = ClockApp::status();
    JsonDocument doc;
    doc["place"] = s.place;
    doc["nightStart"] = s.nightStart;
    doc["nightEnd"] = s.nightEnd;
    doc["nightLevel"] = s.nightLevel;
    doc["nightLight"] = s.nightLight;
    doc["dayLight"] = s.dayLight;
    doc["warmth"] = s.warmth;
    doc["h12"] = s.h12;
    doc["holidays"] = s.holidays;
    doc["church"] = s.church;
    doc["easter"] = s.easter;
    doc["dates"] = s.dates;
    doc["show"] = s.show;
    doc["every"] = s.every;
    doc["photos"] = Gallery::count();
    if (now.hasWeather) {
        doc["weather"]["temp"] = now.weather.temp;
        doc["weather"]["code"] = now.weather.code;
        doc["weather"]["day"] = now.weather.isDay;
        doc["weather"]["age"] = now.weatherAge;
    }
    doc["demo"] = static_cast<int>(now.demo);
    doc["problem"] = now.problem;
    doc["time"] = static_cast<uint32_t>(time(nullptr));
    doc["utcOffset"] = s.utcOffset;
    doc["version"] = PROJECT_VER_STR;
    doc["uptime"] = millis() / 1000;
    doc["free"] = ESP.getFreeHeap();              // NOLINT(readability-static-accessed-through-instance)
    doc["largest"] = ESP.getMaxFreeBlockSize();  // NOLINT(readability-static-accessed-through-instance)
    doc["frame"] = now.frameMicros / 1000;
    doc["signal"] = WiFi.RSSI();
    doc["wifiDrops"] = WiFiManager::dropCount();
    doc["wifiReason"] = WiFiManager::lastDropReason();
    doc["restart"] = ESP.getResetReason();  // NOLINT(readability-static-accessed-through-instance)

    String json;
    serializeJson(doc, json);
    server.sendHeader("Cache-Control", "no-store");
    server.send(HTTP_OK, "application/json", json);
}

static auto readNumber(const String& text, double& out) -> bool { return parseNumber(text.c_str(), out); }

static auto readBrightness(ESP8266WebServer& server, double& level, double& light, double& warmth) -> bool {
    return readNumber(server.arg("level"), level) && level >= 5 && level <= 100 &&
           readNumber(server.arg("light"), light) && light >= 10 && light <= 100 &&
           readNumber(server.arg("warmth"), warmth) && warmth >= 0 && warmth <= 100;
}

static void save(ESP8266WebServer& server) {
    if (locked(server)) {
        return;
    }

    ClockSettings changed = ClockApp::settings();
    const int from = parseClockTime(server.arg("from").c_str());
    const int to = parseClockTime(server.arg("to").c_str());
    double level = 0;
    double light = 0;
    double day = 0;
    double warmth = 0;
    bool ok = from >= 0 && to >= 0 && readBrightness(server, level, light, warmth) &&
              readNumber(server.arg("day"), day) && day >= 10 && day <= 100;

    if (ok) {
        changed.nightStart = from;
        changed.nightEnd = to;
        changed.nightLevel = static_cast<uint8_t>(level);
        changed.nightLight = static_cast<uint8_t>(light);
        changed.dayLight = static_cast<uint8_t>(day);
        changed.warmth = static_cast<uint8_t>(warmth);
        changed.h12 = server.arg("h12") == "1";
        changed.holidays = server.arg("holidays") == "1";
    }

    if (ok && server.hasArg("dates")) {
        String dates = server.arg("dates");
        dates.trim();
        double easter = 0;
        if (dates.length() >= ClockSettings::DATES_SIZE || !datesValid(dates.c_str())) {
            server.send(HTTP_BAD, "text/plain", F("Write birthdays like 24.08, 15.03 (up to ten). Nothing was changed."));
            return;
        }
        ok = readNumber(server.arg("easter"), easter) && easter >= 1 && easter <= 3;
        strlcpy(changed.dates, dates.c_str(), sizeof(changed.dates));
        changed.easter = static_cast<uint8_t>(easter);
        changed.church = server.arg("church") == "1";
    }

    if (ok && server.hasArg("place")) {
        const String place = server.arg("place");
        double lat = 0;
        double lon = 0;
        double offset = 0;
        ok = !place.isEmpty() && place.length() < ClockSettings::PLACE_SIZE && readNumber(server.arg("lat"), lat) &&
             readNumber(server.arg("lon"), lon) && readNumber(server.arg("offset"), offset) &&
             std::fabs(offset) <= 14 * 3600;
        if (ok) {
            strlcpy(changed.place, place.c_str(), sizeof(changed.place));
            changed.lat = static_cast<float>(lat);
            changed.lon = static_cast<float>(lon);
            changed.utcOffset = static_cast<int32_t>(offset);
        }
    }

    if (!ok || !changed.valid()) {
        server.send(HTTP_BAD, "text/plain", F("Something is not filled in correctly. Nothing was changed."));
    } else if (!ClockApp::saveSettings(changed)) {
        server.send(HTTP_FAILED, "text/plain", F("The clock could not save the settings."));
    } else {
        server.send(HTTP_OK, "text/plain", F("Saved."));
    }
}

void ClockPage::registerRoutes(ESP8266WebServer& server) {
    const auto page = [&server]() {
        if (!locked(server)) {
            server.sendHeader("Content-Encoding", "gzip");
            server.send_P(HTTP_OK, "text/html", reinterpret_cast<PGM_P>(SETTINGS_PAGE), sizeof(SETTINGS_PAGE));
        }
    };

    Gallery::registerRoutes(server);
    server.on("/", HTTP_GET, page);
    server.on("/clock", HTTP_GET, page);
    server.on("/clock", HTTP_POST, [&server]() { save(server); });
    server.on("/clock.json", HTTP_GET, [&server]() { sendStatus(server); });
    server.on("/demo", HTTP_POST, [&server]() {
        if (locked(server)) {
            return;
        }
        double wanted = 0;
        if (!readNumber(server.arg("show"), wanted) || wanted < ClockApp::DEMO_OFF || wanted >= ClockApp::DEMO_COUNT) {
            server.send(HTTP_BAD, "text/plain", F("There is no such demo."));
            return;
        }
        ClockApp::setDemo(static_cast<ClockApp::Demo>(static_cast<int>(wanted)));
        server.send(HTTP_OK, "text/plain", F("OK"));
    });
    server.on("/preview", HTTP_POST, [&server]() {
        if (locked(server)) {
            return;
        }
        double level = 0;
        double light = 0;
        double warmth = 0;
        double hertz = DisplayManager::BACKLIGHT_HZ;
        const bool speedOk = !server.hasArg("hz") || (readNumber(server.arg("hz"), hertz) && hertz >= 500 && hertz <= 40000);
        const bool known = speedOk && readBrightness(server, level, light, warmth) &&
                           ClockApp::preview(server.arg("scene"), server.arg("night") == "1",
                                             static_cast<uint8_t>(level), static_cast<uint8_t>(light),
                                             static_cast<uint8_t>(warmth), static_cast<uint32_t>(hertz));
        server.send(known ? HTTP_OK : HTTP_BAD, "text/plain", known ? F("OK") : F("There is no such scene."));
    });
}
