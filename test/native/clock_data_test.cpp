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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "clock/ClockData.h"

static int checks = 0, failures = 0;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static bool weather(const std::string& s, Weather& w) { return parseWeather(s.c_str(), s.size(), w); }
static bool settings(const std::string& s, ClockSettings& c) { return parseSettings(s.c_str(), s.size(), c); }

int main() {
    const std::string good = R"({"utc_offset_seconds":7200,"current_units":{"temperature_2m":"C"},"current":{"time":"x","temperature_2m":-3.6,"weather_code":71,"is_day":0,"wind_speed_10m":8.8}})";
    Weather w{};
    CHECK(weather(good, w));
    CHECK(w.temp == -4 && w.code == 71 && w.wind == 9 && !w.isDay && w.utcOffset == 7200);

    // Whatever is wrong with the answer, the last good weather stays
    for (size_t cut = 0; cut < good.size(); cut++) { CHECK(!weather(good.substr(0, cut), w)); }
    const char* swaps[][2] = {{"-3.6", "null"}, {"-3.6", "\"5\""}, {"-3.6", "400"}, {"71", "300"}, {"71", "-1"}, {"8.8", "-2"},
                              {"7200", "99999999"}, {"7200", "null"}, {"\"is_day\":0,", ""}, {"\"current\"", "\"other\""}};
    for (auto& swap : swaps) {
        std::string bad = good;
        bad.replace(bad.find(swap[0]), strlen(swap[0]), swap[1]);
        CHECK(!weather(bad, w));
    }
    CHECK(!weather("<html>error</html>", w));
    CHECK(w.temp == -4 && w.code == 71 && w.utcOffset == 7200);

    ClockSettings c;
    CHECK(c.valid() && !c.hasPlace());
    CHECK(settings(R"({"place":"Città \"X\"","lat":-33.5,"lon":151.2,"utcOffset":39600,"nightStart":1300,"nightEnd":360,"nightLevel":45,"h12":true,"holidays":false})", c));
    CHECK(!strcmp(c.place, "Città \"X\"") && c.lat == -33.5F && c.utcOffset == 39600 && c.nightLevel == 45 && c.nightLight == 50 && c.dayLight == 100 && c.warmth == 0 && c.h12 && !c.holidays);
    for (const char* bad : {"", "{", "[]", "7", R"({"lat":91})", R"({"nightStart":1440})", R"({"nightLevel":0})", R"({"nightLevel":101})", R"({"nightLight":9})", R"({"nightLight":101})", R"({"dayLight":9})", R"({"dayLight":101})", R"({"warmth":101})", R"({"utcOffset":999999})"}) {
        CHECK(!settings(bad, c));
    }
    CHECK(!settings("{\"place\":\"" + std::string(64, 'a') + "\"}", c));
    CHECK(settings("{\"place\":\"" + std::string(63, 'a') + "\"}", c));

    CHECK(!c.church && settings(R"({"church":true})", c) && c.church && settings("{}", c) && !c.church);
    CHECK(c.easter == 3 && !strcmp(c.dates, "") && c.show == 0);
    CHECK(c.every == 60 && settings(R"({"every":30})", c) && c.every == 30 && settings(R"({"every":3600})", c));
    for (const char* bad : {R"({"every":9})", R"({"every":0})", R"({"every":3601})"}) { CHECK(!settings(bad, c)); }
    CHECK(settings(R"({"show":2})", c) && c.show == 2 && !settings(R"({"show":3})", c) && settings(R"({"show":0})", c));
    CHECK(settings(R"({"easter":2,"dates":"24.08, 1.3"})", c) && c.easter == 2 && datesContain(c.dates, 8, 24) && datesContain(c.dates, 3, 1) && !datesContain(c.dates, 3, 2));
    for (const char* bad : {R"({"easter":0})", R"({"easter":4})", R"({"dates":"24/08"})"}) { CHECK(!settings(bad, c)); }
    CHECK(!settings("{\"dates\":\"" + std::string(72, ' ') + "\"}", c) && c.easter == 2);
    for (const char* ok : {"", "24.08", "01.01,29.02 31.12", "1.1, 2.2, "}) { CHECK(datesValid(ok)); }
    for (const char* bad : {",", " 1.1", "32.01", "30.02", "31.04", "0.5", "5.0", "5.13", "24.08.1990", "24", "24.", "a.b", "24.8x", "124.08", "24-08"}) { CHECK(!datesValid(bad) && !datesContain(bad, 8, 24)); }

    CHECK(parseClockTime("00:00") == 0 && parseClockTime("21:05") == 1265 && parseClockTime("23:59") == 1439);
    for (const char* bad : {"", "24:00", "12:60", "1:00", "12-00", "ab:cd", "12:000", "-1:00"}) { CHECK(parseClockTime(bad) == -1); }

    CHECK(isNight(1260, 1260, 420) && isNight(0, 1260, 420) && isNight(419, 1260, 420) && !isNight(420, 1260, 420) && !isNight(1259, 1260, 420));
    CHECK(isNight(60, 60, 120) && !isNight(120, 60, 120) && !isNight(0, 0, 0));

    // Every hour from 2020 to 2060 against the computer's own calendar
    double n = 7;
    for (const char* bad : {"", "-", ".", "-.", "nan", "inf", "1e5", "0x10", " 1", "1 ", "1.2.3", "--1", "+1", "123456789012345678"}) { CHECK(!parseNumber(bad, n) && n == 7); }
    for (const char* text : {"0", "-1", "3", "5.", ".5", "0.5", "100", "-0.25", "43.21667", "27.91667", "-179.99999", "7200", "40000"}) { CHECK(parseNumber(text, n) && n == strtod(text, nullptr)); }

    CHECK(sameOrigin("", "192.168.1.35") && sameOrigin("", "") && sameOrigin("http://192.168.1.35", "192.168.1.35") && sameOrigin("http://127.0.0.1:8765", "127.0.0.1:8765"));
    CHECK(!sameOrigin("null", "192.168.1.35") && !sameOrigin("http://evil.example", "192.168.1.35") && !sameOrigin("https://192.168.1.35", "192.168.1.35"));
    CHECK(!sameOrigin("http://192.168.1.35.evil.example", "192.168.1.35") && !sameOrigin("http://192.168.1.35:81", "192.168.1.35") && !sameOrigin("http://", ""));

    int wrong = 0;
    for (int64_t t = 1577836800; t < 2840140800; t += 3600) {
        const time_t shifted = t + 7200;
        tm e{};
        gmtime_r(&shifted, &e);
        const LocalTime l = localTime(t, 7200);
        wrong += l.year != e.tm_year + 1900 || l.month != e.tm_mon + 1 || l.day != e.tm_mday || l.hour != e.tm_hour || l.minute != e.tm_min;
    }
    CHECK(wrong == 0);
    const LocalTime eve = localTime(1798754100, 7200);
    CHECK(eve.year == 2026 && eve.month == 12 && eve.day == 31 && eve.hour == 23 && eve.minute == 55);

    failures ? printf("%d of %d checks failed\n", failures, checks) : printf("all passed: %d checks\n", checks);
    return failures != 0;
}
