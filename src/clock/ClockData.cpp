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

#include "clock/ClockData.h"

#include <ArduinoJson.h>

#include <cmath>
#include <cstring>

static constexpr int32_t MAX_OFFSET = 14 * 3600;
static constexpr int DAY_MINUTES = 1440;
static constexpr int DAY_SECONDS = 86400;

/**
 * @brief Read one date and what separates it from the next one. Returns nullptr when it is not a date.
 */
static auto readDate(const char* text, int& month, int& day) -> const char* {
    static constexpr uint8_t DAYS[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const auto number = [&text]() {
        int value = 0;
        int digits = 0;
        for (; *text >= '0' && *text <= '9' && digits < 3; text++, digits++) {
            value = value * 10 + *text - '0';
        }
        return digits == 1 || digits == 2 ? value : 0;
    };

    day = number();
    if (*text++ != '.') {
        return nullptr;
    }
    month = number();
    if (month < 1 || month > 12 || day < 1 || day > DAYS[month - 1] || (*text != '\0' && *text != ',' && *text != ' ')) {
        return nullptr;
    }
    while (*text == ',' || *text == ' ') {
        text++;
    }

    return text;
}

auto datesValid(const char* text) -> bool {
    int month = 0;
    int day = 0;
    while (text != nullptr && *text != '\0') {
        text = readDate(text, month, day);
    }

    return text != nullptr;
}

auto datesContain(const char* text, int month, int day) -> bool {
    int m = 0;
    int d = 0;
    while (text != nullptr && *text != '\0') {
        text = readDate(text, m, d);
        if (text != nullptr && m == month && d == day) {
            return true;
        }
    }

    return false;
}

auto ClockSettings::valid() const -> bool {
    return std::isfinite(lat) && std::isfinite(lon) && std::fabs(lat) <= 90 && std::fabs(lon) <= 180 &&
           utcOffset >= -MAX_OFFSET && utcOffset <= MAX_OFFSET && nightStart < DAY_MINUTES && nightEnd < DAY_MINUTES &&
           nightLevel >= 5 && nightLevel <= 100 &&
           nightLight >= 10 && nightLight <= 100 && dayLight >= 10 && dayLight <= 100 && warmth <= 100 && std::strlen(place) < PLACE_SIZE &&
           easter >= 1 && easter <= 3 && show <= 2 && every >= 10 && every <= 3600 && std::strlen(dates) < DATES_SIZE && datesValid(dates);
}

auto parseWeather(const char* json, size_t length, Weather& out) -> bool {
    JsonDocument doc;
    if (deserializeJson(doc, json, length)) {
        return false;
    }

    const JsonVariantConst now = doc["current"];
    const JsonVariantConst temp = now["temperature_2m"];
    const JsonVariantConst code = now["weather_code"];
    const JsonVariantConst wind = now["wind_speed_10m"];
    const JsonVariantConst isDay = now["is_day"];
    const JsonVariantConst offset = doc["utc_offset_seconds"];

    if (!temp.is<float>() || !code.is<int>() || !wind.is<float>() || !isDay.is<int>() || !offset.is<int32_t>()) {
        return false;
    }

    const float degrees = temp.as<float>();
    const float speed = wind.as<float>();
    const int wmo = code.as<int>();
    const int32_t shift = offset.as<int32_t>();

    // "not a number" fails every comparison, so these two must stay negated. NOLINTNEXTLINE(readability-simplify-boolean-expr)
    if (!(std::fabs(degrees) < 90) || !(speed >= 0 && speed < 500) || wmo < 0 || wmo > 99 || shift < -MAX_OFFSET ||
        shift > MAX_OFFSET) {
        return false;
    }

    out.temp = static_cast<int8_t>(std::lround(degrees));
    out.code = static_cast<uint8_t>(wmo);
    out.wind = static_cast<uint8_t>(speed > 255 ? 255 : std::lround(speed));
    out.isDay = isDay.as<int>() != 0;
    out.utcOffset = shift;

    return true;
}

auto parseSettings(const char* json, size_t length, ClockSettings& out) -> bool {
    JsonDocument doc;
    if (deserializeJson(doc, json, length) || !doc.is<JsonObject>()) {
        return false;
    }

    ClockSettings read;
    const char* place = doc["place"] | "";
    if (std::strlen(place) >= ClockSettings::PLACE_SIZE) {
        return false;
    }
    std::strcpy(read.place, place);
    read.lat = doc["lat"] | read.lat;
    read.lon = doc["lon"] | read.lon;
    read.utcOffset = doc["utcOffset"] | read.utcOffset;
    read.nightStart = doc["nightStart"] | read.nightStart;
    read.nightEnd = doc["nightEnd"] | read.nightEnd;
    read.nightLevel = doc["nightLevel"] | read.nightLevel;
    read.nightLight = doc["nightLight"] | read.nightLight;
    read.dayLight = doc["dayLight"] | read.dayLight;
    read.warmth = doc["warmth"] | read.warmth;
    read.h12 = doc["h12"] | read.h12;
    read.holidays = doc["holidays"] | read.holidays;
    read.church = doc["church"] | read.church;
    read.easter = doc["easter"] | read.easter;
    read.show = doc["show"] | read.show;
    read.every = doc["every"] | read.every;
    const char* dates = doc["dates"] | "";
    if (std::strlen(dates) >= ClockSettings::DATES_SIZE) {
        return false;
    }
    std::strcpy(read.dates, dates);

    if (!read.valid()) {
        return false;
    }
    out = read;

    return true;
}

auto parseClockTime(const char* text) -> int {
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    if (std::strlen(text) != 5 || !digit(text[0]) || !digit(text[1]) || text[2] != ':' || !digit(text[3]) ||
        !digit(text[4])) {
        return -1;
    }

    const int hour = (text[0] - '0') * 10 + text[1] - '0';
    const int minute = (text[3] - '0') * 10 + text[4] - '0';

    return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

auto parseNumber(const char* text, double& out) -> bool {
    static constexpr int MAX_DIGITS = 17;  // more do not fit into a double
    const bool minus = *text == '-';
    double value = 0;
    double scale = 0;  // 0 until the decimal point
    int digits = 0;

    for (const char* c = minus ? text + 1 : text; *c != '\0'; c++) {
        if (*c == '.' && scale == 0) {
            scale = 1;
        } else if (*c >= '0' && *c <= '9' && ++digits <= MAX_DIGITS) {
            value = value * 10 + (*c - '0');
            scale *= 10;
        } else {
            return false;
        }
    }
    if (digits == 0) {
        return false;
    }

    value = scale > 1 ? value / scale : value;
    out = minus ? -value : value;

    return true;
}

auto sameOrigin(const char* origin, const char* host) -> bool {
    static constexpr char SCHEME[] = "http://";
    static constexpr size_t SCHEME_LENGTH = sizeof(SCHEME) - 1;

    return origin[0] == '\0' || (host[0] != '\0' && std::strncmp(origin, SCHEME, SCHEME_LENGTH) == 0 &&
                                 std::strcmp(origin + SCHEME_LENGTH, host) == 0);
}

auto localTime(int64_t utcSeconds, int32_t utcOffset) -> LocalTime {
    const int64_t local = utcSeconds + utcOffset;
    const auto days = static_cast<int32_t>(local / DAY_SECONDS);
    const auto rest = static_cast<int32_t>(local % DAY_SECONDS);

    // Days to a calendar date, counting years from 1 March so that the leap day comes last
    const int32_t z = days + 719468;
    const int32_t era = z / 146097;
    const int32_t doe = z - era * 146097;
    const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int32_t mp = (5 * doy + 2) / 153;
    const int32_t month = mp < 10 ? mp + 3 : mp - 9;

    LocalTime out;
    out.year = static_cast<int16_t>(yoe + era * 400 + (month <= 2 ? 1 : 0));
    out.month = static_cast<uint8_t>(month);
    out.day = static_cast<uint8_t>(doy - (153 * mp + 2) / 5 + 1);
    out.hour = static_cast<uint8_t>(rest / 3600);
    out.minute = static_cast<uint8_t>(rest / 60 % 60);

    return out;
}

auto isNight(int minuteOfDay, int start, int end) -> bool {
    return start <= end ? minuteOfDay >= start && minuteOfDay < end : minuteOfDay >= start || minuteOfDay < end;
}
