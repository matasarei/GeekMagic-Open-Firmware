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

#ifndef CLOCK_DATA_H
#define CLOCK_DATA_H

#include <cstddef>
#include <cstdint>

// Weather, time and settings logic without Arduino calls, so test/native can run it on a computer.

struct Weather {
    int8_t temp;
    uint8_t code;  // WMO weather code
    uint8_t wind;  // km/h
    bool isDay;
    int32_t utcOffset;  // seconds
};

struct ClockSettings {
    static constexpr size_t PLACE_SIZE = 64;
    static constexpr size_t DATES_SIZE = 72;  // ten dates

    char place[PLACE_SIZE] = "";  // empty until a city is chosen
    float lat = 0;
    float lon = 0;
    int32_t utcOffset = 0;      // the last known one, used until the weather answers
    uint16_t nightStart = 1260;  // minutes after midnight
    uint16_t nightEnd = 420;
    uint8_t nightLevel = 30;  // percent, brightness of the colours
    uint8_t nightLight = 50;  // percent, backlight
    uint8_t dayLight = 100;   // percent, backlight
    uint8_t warmth = 0;       // percent, by day; nights are at least half warm
    bool h12 = false;
    bool holidays = true;
    bool church = false;      // Christmas, Easter and Saint Nicholas
    uint8_t easter = 3;       // EasterKind, for Christmas too: 1 western, 2 orthodox, 3 both
    uint8_t show = 0;         // 0 clock, 1 photos, 2 both in turns
    uint16_t every = 60;      // seconds until the next photo, or for each turn
    char dates[DATES_SIZE] = "";  // birthdays, "24.08, 15.03"

    bool hasPlace() const { return place[0] != '\0'; }
    bool valid() const;
};

struct LocalTime {
    int16_t year;
    uint8_t month, day, hour, minute;
};

/** Read an Open-Meteo answer. Leaves `out` alone and returns false unless every value is there and makes sense. */
bool parseWeather(const char* json, size_t length, Weather& out);

bool parseSettings(const char* json, size_t length, ClockSettings& out);

/** Read "HH:MM" as minutes after midnight, -1 if it is not a time. */
int parseClockTime(const char* text);

/**
 * Read a decimal number like -12.5, false if the text is anything else ("nan" and "1e5" too). Used instead of
 * strtod(), which adds 9 KB to the program.
 */
bool parseNumber(const char* text, double& out);

/**
 * Whether a request comes from the clock's own page. Browsers name the page in the Origin header, so another website
 * cannot send commands or firmware. Programs like curl send no Origin and stay allowed.
 */
bool sameOrigin(const char* origin, const char* host);

LocalTime localTime(int64_t utcSeconds, int32_t utcOffset);

/** Whether the text is empty or days like "24.08, 15.03". */
bool datesValid(const char* text);

bool datesContain(const char* text, int month, int day);

bool isNight(int minuteOfDay, int start, int end);

#endif  // CLOCK_DATA_H
