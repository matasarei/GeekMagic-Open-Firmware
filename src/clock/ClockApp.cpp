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

#include "clock/ClockApp.h"
#include "clock/Gallery.h"

#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <Logger.h>
#include <feed.h>
#include <aurora.h>
#include <fire.h>
#include <lava.h>
#include <life.h>
#include <galaxy.h>
#include <matrix.h>
#include <planet.h>
#include <scene.h>

#include <ctime>

#include "display/DisplayManager.h"
#include "display/ScreenFeed.h"
#include "wireless/WiFiManager.h"

extern WiFiManager* wifiManager;
extern const char* AP_SSID;
extern const char* AP_PASSWORD;

static constexpr const char* TAG = "Clock";
static constexpr const char* FILE_NAME = "/crystal-clock.json";
static constexpr const char* TEMP_NAME = "/crystal-clock.new";
static constexpr const char* WEATHER_HOST = "api.open-meteo.com";
static constexpr uint16_t HTTP_PORT = 80;
static constexpr size_t MAX_SETTINGS_BYTES = 512;
static constexpr size_t MAX_ANSWER_BYTES = 2048;

static constexpr uint32_t FRAME_MS = 50;
static constexpr uint32_t REST_MS = 12;        // free time after each frame for Wi-Fi and the settings page
static constexpr int LINES_PER_YIELD = 24;
static constexpr uint32_t PREVIEW_MS = 20000;
static constexpr uint32_t BRIGHTNESS_PREVIEW_MS = 8000;
static constexpr uint32_t WEATHER_EVERY_MS = 600000;
static constexpr uint32_t WEATHER_RETRY_MS = 60000;
static constexpr uint32_t WEATHER_TIMEOUT_MS = 8000;
static constexpr uint32_t WEATHER_CONNECT_MS = 2000;
static constexpr uint32_t WEATHER_TOO_OLD_MS = 3UL * 3600UL * 1000UL;
static constexpr uint32_t MEASURE_MS = 10000;
static constexpr time_t REASONABLE_EPOCH = 1600000000;
static constexpr uint8_t FULL_LEVEL = 255;
static constexpr uint8_t FADE_STEP = 2;
static constexpr uint8_t FULL_LIGHT = 100;
static constexpr uint8_t NIGHT_WARMTH = 50;
static constexpr uint8_t FRAMES_PER_LIGHT_STEP = 2;

static ClockSettings config;

static uint8_t* buffer = nullptr;
alignas(4) static uint16_t lines[2][kW];  // one is being sent while the other is being drawn
static bool redraw = true;
static uint32_t lastFrameMs = 0;
static uint32_t pauseStartMs = 0;
static uint32_t pauseMs = 0;
static uint8_t level = FULL_LEVEL;
static uint8_t light = FULL_LIGHT;
static uint8_t lightWait = 0;
static String shownMessage;
static uint32_t worstMicros = 0;
static uint32_t reportedMicros = 0;
static uint32_t measureStartMs = 0;

static WiFiClient client;
static String answer;
static Weather weather;
static bool hasWeather = false;
static bool fetching = false;
static uint32_t fetchStartMs = 0;
static uint32_t nextFetchMs = 0;
static uint32_t weatherMs = 0;
static uint8_t fetchHour = 0;
static const char* problem = "";

struct Preview {
    const char* name;
    Holiday holiday;
    uint8_t code;
};
static constexpr Preview PREVIEWS[] = {
    {"tree", HOLIDAY_TREE, 0}, {"fireworks", HOLIDAY_FIREWORKS, 0}, {"clear", HOLIDAY_OFF, 0},
    {"clouds", HOLIDAY_OFF, 2}, {"rain", HOLIDAY_OFF, 63},          {"snow", HOLIDAY_OFF, 73},
    {"fog", HOLIDAY_OFF, 45},   {"storm", HOLIDAY_OFF, 95},
    {"programmer", HOLIDAY_PROGRAMMER, 0}, {"pi", HOLIDAY_PI, 0}, {"sabers", HOLIDAY_SABERS, 0}, {"pumpkin", HOLIDAY_PUMPKIN, 0},
    {"hearts", HOLIDAY_HEARTS, 0}, {"rocket", HOLIDAY_ROCKET, 0}, {"flowers", HOLIDAY_FLOWERS, 0}, {"eggs", HOLIDAY_EGGS, 0},
    {"cake", HOLIDAY_CAKE, 0}, {"fools", HOLIDAY_FOOLS, 0}, {"meteors", HOLIDAY_METEORS, 0}, {"cat", HOLIDAY_CAT, 0},
    {"globe", HOLIDAY_GLOBE, 0}, {"boot", HOLIDAY_BOOT, 0}, {"beer", HOLIDAY_BEER, 0}, {"dragon", HOLIDAY_DRAGON, 0},
    {"bells", HOLIDAY_BELLS, 0},
};
static constexpr Preview BRIGHTNESS_PREVIEW = {"now", HOLIDAY_AUTO, 0};  // the real scene, only the brightness changes
static const Preview* previewScene = nullptr;
static bool previewNight = false;
static uint8_t previewLevel = 0;
static uint8_t previewLight = 0;
static uint8_t previewWarmth = 0;
static uint32_t previewHertz = DisplayManager::BACKLIGHT_HZ;
static uint32_t previewStartMs = 0;

static ClockApp::Demo demo = ClockApp::DEMO_OFF;
static uint32_t demoMs = 0;
static bool demoReady = false;  // false when something else has used the picture buffer
static constexpr int CELLS_PER_YIELD = 12;
static constexpr uint32_t CHOSEN_PHOTO_MS = 10000;

static int photo = -1;
static long photoTurnNumber = 0;  // when this photo was chosen
static time_t photosStart = 0;    // the turns are counted from here; the odd ones are for the photos
static int chosenPhoto = -1;  // from the gallery page
static uint32_t chosenMs = 0;
static bool photoShown = false;  // the clock has to be drawn again after it

static auto writeSettings(const ClockSettings& s) -> bool {
    JsonDocument doc;
    doc["place"] = s.place;
    doc["lat"] = s.lat;
    doc["lon"] = s.lon;
    doc["utcOffset"] = s.utcOffset;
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
    doc["show"] = s.show;
    doc["every"] = s.every;
    doc["dates"] = s.dates;

    // Write a new file and swap it in, so a power cut cannot leave half a file
    File file = LittleFS.open(TEMP_NAME, "w");
    if (!file) {
        return false;
    }
    const size_t expected = measureJson(doc);
    const bool written = serializeJson(doc, file) == expected;
    file.close();

    return written && LittleFS.rename(TEMP_NAME, FILE_NAME);
}

static void readSettings() {
    File file = LittleFS.open(FILE_NAME, "r");
    if (!file) {
        return;
    }

    const size_t size = file.size();
    if (size > 0 && size <= MAX_SETTINGS_BYTES) {
        char text[MAX_SETTINGS_BYTES];
        const size_t got = file.readBytes(text, size);
        if (!parseSettings(text, got, config)) {
            Logger::warn("The settings file is damaged, using the defaults", TAG);
        }
    }
    file.close();
}

static void finishFetch(const char* error) {
    client.stop();
    answer = String();
    fetching = false;
    problem = error;
    nextFetchMs = millis() + (error[0] == '\0' ? WEATHER_EVERY_MS : WEATHER_RETRY_MS);

    if (error[0] != '\0') {
        Logger::warn(error, TAG);
    }
}

static void readAnswer() {
    if (!answer.startsWith("HTTP/1.1 200") && !answer.startsWith("HTTP/1.0 200")) {
        finishFetch("The weather service refused the request");
        return;
    }

    const int body = answer.indexOf("\r\n\r\n");
    Weather fresh;
    if (body < 0 || !parseWeather(answer.c_str() + body + 4, answer.length() - body - 4, fresh)) {
        finishFetch("The weather answer makes no sense");
        return;
    }

    weather = fresh;
    hasWeather = true;
    weatherMs = millis();

    if (config.utcOffset != fresh.utcOffset) {  // twice a year, so flash wear does not matter
        config.utcOffset = fresh.utcOffset;
        writeSettings(config);
    }
    finishFetch("");
}

/**
 * @brief Fetch the weather bit by bit between frames. Only opening the connection makes the picture wait.
 */
static void updateWeather(uint8_t hour) {
    const uint32_t now = millis();

    if (hasWeather && now - weatherMs > WEATHER_TOO_OLD_MS) {
        hasWeather = false;
    }

    if (!fetching) {
        // A new hour may be a change to or from summer time, so do not wait for the usual ten minutes
        const bool newHour = hasWeather && hour != fetchHour && problem[0] == '\0';
        if (!config.hasPlace() || (static_cast<int32_t>(now - nextFetchMs) < 0 && !newHour)) {
            return;
        }

        fetchHour = hour;
        client.setTimeout(WEATHER_CONNECT_MS);
        if (client.connect(WEATHER_HOST, HTTP_PORT) == 0) {
            finishFetch("The weather service does not answer");
            return;
        }

        String request = F("GET /v1/forecast?latitude=");
        request += String(config.lat, 4);
        request += F("&longitude=");
        request += String(config.lon, 4);
        request += F("&current=temperature_2m,weather_code,is_day,wind_speed_10m&timezone=auto HTTP/1.0\r\nHost: ");
        request += WEATHER_HOST;
        request += F("\r\nUser-Agent: cube-remix\r\nConnection: close\r\n\r\n");
        client.print(request);
        answer.reserve(1024);
        fetching = true;
        fetchStartMs = millis();
        return;
    }

    char chunk[129];
    while (client.available() > 0) {
        const int got = client.read(reinterpret_cast<uint8_t*>(chunk), sizeof(chunk) - 1);
        if (got <= 0) {
            break;
        }
        chunk[got] = '\0';
        answer += chunk;
        if (answer.length() > MAX_ANSWER_BYTES) {
            finishFetch("The weather answer is too long");
            return;
        }
    }

    if (client.connected() == 0 && client.available() == 0) {
        readAnswer();
    } else if (now - fetchStartMs > WEATHER_TIMEOUT_MS) {
        finishFetch("The weather service is too slow");
    }
}

/**
 * @brief Send one half of the screen, turning colour numbers into colours line by line
 */
static void push(int16_t top, const uint16_t palette[16]) {
    auto* gfx = static_cast<Arduino_TFT*>(DisplayManager::getGfx());
    const uint8_t* from = buffer;

    gfx->startWrite();
    gfx->writeAddrWindow(0, top, kW, kZoneH);
    for (int y = 0; y < kZoneH; y++) {
        uint16_t* line = lines[y & 1];
        for (int x = 0; x < kW; x += 2) {
            const uint8_t pair = *from++;
            line[x] = palette[pair & 0x0F];
            line[x + 1] = palette[pair >> 4];
            if (x % 16 == 0) {
                feedScreen();
            }
        }
        ScreenFeed::start(line);
        if (y % LINES_PER_YIELD == LINES_PER_YIELD - 1) {
            yield();  // Wi-Fi must get a turn every few milliseconds
        }
    }
    ScreenFeed::finish();
    gfx->endWrite();
}

static void showMessage(const String& text) {
    if (!redraw && text == shownMessage) {
        return;
    }

    DisplayManager::drawMessage(text);
    shownMessage = text;
    redraw = false;
}

static auto messageInsteadOfClock(time_t now) -> String {
    if (wifiManager != nullptr && wifiManager->isApMode()) {
        String text = wifiManager->problem();
        text += F("\n\1Join Wi-Fi:\n");
        text += AP_SSID;
        text += F("\n\1Password:\n");
        text += AP_PASSWORD;
        text += F("\n\1Then open:\n192.168.4.1");
        return text;
    }
    if (!config.hasPlace()) {
        return "\1Choose your city\n\nOpen in a browser:\n" + WiFi.localIP().toString();
    }
    if (now < REASONABLE_EPOCH) {
        return "\1Getting the time\n\n" + WiFi.localIP().toString();
    }

    return "";
}

static void endPreview() {
    const uint32_t previewMs = previewScene == &BRIGHTNESS_PREVIEW ? BRIGHTNESS_PREVIEW_MS : PREVIEW_MS;
    if (previewScene != nullptr && millis() - previewStartMs >= previewMs) {
        previewScene = nullptr;
        redraw = true;
    }
}

static void drawMatrix(uint32_t elapsed, bool changed) {
    static_assert(kMatrixSignBytes + kSignPixels * sizeof(uint16_t) <= kBufBytes, "the signs must fit into the picture buffer");
    uint8_t* const signs = buffer + kSignPixels * sizeof(uint16_t);
    auto* pixels = reinterpret_cast<uint16_t*>(buffer);
    if (!demoReady) {
        if (!matrixSigns(signs)) {
            memset(signs, 0, kMatrixSignBytes);
        }
        demoReady = true;
        changed = true;
    }
    if (changed) {
        matrixRedraw();
    }
    matrixStep(elapsed);

    auto* gfx = static_cast<Arduino_TFT*>(DisplayManager::getGfx());
    int drawnCells = 0;
    gfx->startWrite();
    for (int cell = matrixNext(0); cell >= 0; cell = matrixNext(cell + 1)) {
        matrixDraw(signs, cell, level, pixels);
        gfx->writeAddrWindow(static_cast<int16_t>(cell % kMatrixCols * kSignW), static_cast<int16_t>(cell / kMatrixCols * kSignH), kSignW, kSignH);
        gfx->writePixels(pixels, kSignPixels);
        if (++drawnCells % CELLS_PER_YIELD == 0) {
            yield();
        }
    }
    gfx->endWrite();
}

/**
 * @brief Send the screen line by line, or every second line of it
 */
template <typename LineMaker>
static void pushLines(LineMaker make, int first = 0, int step = 1) {
    auto* gfx = static_cast<Arduino_TFT*>(DisplayManager::getGfx());
    gfx->startWrite();
    if (step == 1) {
        gfx->writeAddrWindow(0, 0, kW, kW);
    }
    for (int y = first, count = 1; y < kW; y += step, count++) {
        uint16_t* line = lines[count & 1];
        make(y, line);
        if (step != 1) {
            ScreenFeed::finish();
            gfx->writeAddrWindow(0, static_cast<int16_t>(y), kW, 1);
        }
        ScreenFeed::start(line);
        if (count % LINES_PER_YIELD == 0) {
            yield();
        }
    }
    ScreenFeed::finish();
    gfx->endWrite();
}

static void drawFire(uint32_t elapsed, bool changed) {
    static_assert(sizeof(Fire) <= kBufBytes && kFireW == kW, "the fire must fit into the picture buffer");
    auto& fire = *reinterpret_cast<Fire*>(buffer);
    if (!demoReady) {
        fireReset(fire, micros());
        demoReady = true;
        changed = true;
    }
    if (changed) {
        fireColours(fire, level);
    }
    fireStep(fire, elapsed);
    yield();

    pushLines([&fire](int y, uint16_t* line) { fireLine(fire, y, line); });
}

static void drawLife(uint32_t elapsed, bool changed) {
    static_assert(sizeof(Life) <= kBufBytes && kLifeW == kW, "the world must fit into the picture buffer");
    auto& life = *reinterpret_cast<Life*>(buffer);
    if (!demoReady) {
        lifeReset(life, micros());
        demoReady = true;
        changed = true;
    }
    if (changed) {
        lifeColours(life, level);
    }
    lifeStep(life, elapsed);

    pushLines([&life](int y, uint16_t* line) { lifeLine(life, y, line); });
}

static void drawPlanet(uint32_t elapsed, time_t now) {
    static_assert(sizeof(Planet) <= kBufBytes && kPlanetW == kW, "the planet must fit into the picture buffer");
    auto& planet = *reinterpret_cast<Planet*>(buffer);
    // Without a city, a place in the middle of the time zone
    const float lat = config.hasPlace() ? config.lat : 45;
    const float lon = config.hasPlace() ? config.lon : static_cast<float>(config.utcOffset) / 240;
    if (!demoReady) {
        planetReset(planet, micros(), lon);
        demoReady = true;
        yield();
    }

    tm utc{};
    gmtime_r(&now, &utc);
    bool morning = false;
    const int sun = planetSun(utc.tm_yday + 1, utc.tm_hour * 60 + utc.tm_min, lat, lon, morning);
    planetStep(planet, elapsed, sun, morning, level);

    // Half of the lines each time: it turns so slowly that nobody can see it, and the Wi-Fi gets more time
    static int odd = 0;
    odd ^= 1;
    pushLines([&planet](int y, uint16_t* line) { planetLine(planet, y, line); }, odd, 2);
}

static void drawAurora(uint32_t elapsed) {
    static_assert(sizeof(Aurora) <= kBufBytes && kAuroraW == kW, "the northern lights must fit into the picture buffer");
    auto& aurora = *reinterpret_cast<Aurora*>(buffer);
    if (!demoReady) {
        auroraReset(aurora, micros());
        demoReady = true;
    }
    aurora.level = level;
    auroraStep(aurora, elapsed);
    yield();

    pushLines([&aurora](int y, uint16_t* line) { auroraLine(aurora, y, line); });
}

static void drawLava(uint32_t elapsed) {
    static_assert(sizeof(Lava) <= kBufBytes && kLavaW == kW, "the lava lamp must fit into the picture buffer");
    auto& lava = *reinterpret_cast<Lava*>(buffer);
    if (!demoReady) {
        lavaReset(lava, micros());
        demoReady = true;
    }
    lava.level = level;
    lavaStep(lava, elapsed);
    yield();

    pushLines([&lava](int y, uint16_t* line) { lavaLine(lava, y, line); });
}

static void drawGalaxy(uint32_t elapsed) {
    static_assert(sizeof(Galaxy) <= kBufBytes && kGalaxyW == kW, "the galaxy must fit into the picture buffer");
    auto& galaxy = *reinterpret_cast<Galaxy*>(buffer);
    if (!demoReady) {
        galaxyReset(galaxy, micros());
        demoReady = true;
        yield();
    }
    galaxyColours(galaxy, level);
    galaxyStep(galaxy, elapsed);
    yield();

    pushLines([&galaxy](int y, uint16_t* line) { galaxyLine(galaxy, y, line); });
}

/**
 * @brief Set the brightness for a demo or a photo. True if everything has to be drawn again.
 */
static auto applyBrightness(time_t now) -> bool {
    const LocalTime local = localTime(now, config.utcOffset);
    bool night = isNight(local.hour * 60 + local.minute, config.nightStart, config.nightEnd);
    uint8_t nightLevel = config.nightLevel;
    uint8_t backlight = night ? config.nightLight : config.dayLight;
    if (previewScene != nullptr) {
        night = previewNight;
        nightLevel = previewLevel;
        backlight = previewLight;
    }

    // New Year is never dimmed, in this mode either
    State date{};
    date.year = local.year;
    date.month = local.month;
    date.day = local.day;
    date.hour = local.hour;
    date.minute = local.minute;
    if (config.holidays && previewScene == nullptr && activeHoliday(date) == HOLIDAY_FIREWORKS) {
        night = false;
        backlight = FULL_LIGHT;
    }

    const auto wanted = static_cast<uint8_t>(night ? FULL_LEVEL * nightLevel / 100 : FULL_LEVEL);
    const bool changed = redraw || wanted != level;
    redraw = false;
    level = wanted;
    light = backlight;
    DisplayManager::setBacklight(light);

    return changed;
}

static auto turnNumber(time_t now) -> long { return static_cast<long>((now - photosStart) / config.every); }

/**
 * @brief Whether it is the turn of the photos: every other time, always, or just now from the gallery page
 */
static auto photoTurn(time_t now) -> bool {
    if (chosenPhoto >= 0) {
        return true;
    }
    return demo == ClockApp::DEMO_OFF && Gallery::count() > 0 && (config.show == 1 || (config.show == 2 && turnNumber(now) % 2 == 1));
}

static void drawPhoto(time_t now) {
    static_assert(sizeof(Photo) <= kBufBytes, "a photo must fit into the picture buffer");
    bool changed = applyBrightness(now);
    const long turn = chosenPhoto >= 0 ? -1 - chosenPhoto : turnNumber(now);
    if (turn != photoTurnNumber) {
        photoTurnNumber = turn;
        photo = chosenPhoto >= 0 ? chosenPhoto : Gallery::next();
        changed = true;
    }
    if (changed && !Gallery::draw(photo, *reinterpret_cast<Photo*>(buffer), level)) {
        DisplayManager::getGfx()->fillScreen(0);  // removed or damaged; the next one comes soon
    }
}

static void drawDemo(time_t now) {
    const bool changed = applyBrightness(now);

    const uint32_t ms = millis();
    const uint32_t elapsed = ms - demoMs;
    demoMs = ms;
    if (demo == ClockApp::DEMO_FIRE) {
        drawFire(elapsed, changed);
    } else if (demo == ClockApp::DEMO_PLANET) {
        drawPlanet(elapsed, now);
    } else if (demo == ClockApp::DEMO_LIFE) {
        drawLife(elapsed, changed);
    } else if (demo == ClockApp::DEMO_AURORA) {
        drawAurora(elapsed);
    } else if (demo == ClockApp::DEMO_LAVA) {
        drawLava(elapsed);
    } else if (demo == ClockApp::DEMO_GALAXY) {
        drawGalaxy(elapsed);
    } else {
        drawMatrix(elapsed, changed);
    }
}

static void drawFrame(time_t now) {
    const LocalTime local = localTime(now, config.utcOffset);
    const uint32_t ms = millis();
    bool night = isNight(local.hour * 60 + local.minute, config.nightStart, config.nightEnd);

    State s{};
    s.ms = ms;
    s.year = local.year;
    s.month = local.month;
    s.day = local.day;
    s.hour = local.hour;
    s.minute = local.minute;
    s.h12 = config.h12;
    s.holiday = config.holidays ? HOLIDAY_AUTO : HOLIDAY_OFF;
    s.easter = config.church ? config.easter : 0;
    s.birthday = datesContain(config.dates, s.month, s.day);
    s.wmo = hasWeather ? weather.code : kNoWeather;
    s.temp = hasWeather ? weather.temp : static_cast<int8_t>(0);
    s.wind = hasWeather ? weather.wind : 0;
    s.isDay = hasWeather ? weather.isDay : !night;

    uint8_t nightLevel = config.nightLevel;
    uint8_t warmth = config.warmth;
    uint8_t backlight = night ? config.nightLight : config.dayLight;
    if (previewScene != nullptr) {
        nightLevel = previewLevel;
        backlight = previewLight;
        warmth = previewWarmth;
        night = previewNight;
        if (previewScene != &BRIGHTNESS_PREVIEW) {
            s.holiday = previewScene->holiday;
            s.wmo = previewScene->code;
            s.isDay = !previewNight;
        }
    }

    const auto target = static_cast<uint8_t>(night ? FULL_LEVEL * nightLevel / 100 : FULL_LEVEL);
    if (redraw || previewScene != nullptr) {
        level = target;
    } else if (level > target) {
        level = level - target > FADE_STEP ? level - FADE_STEP : target;
    } else if (level < target) {
        level = target - level > FADE_STEP ? level + FADE_STEP : target;
    }
    s.level = level;

    uint8_t lightTarget = FULL_LIGHT;
    if (activeHoliday(s) != HOLIDAY_FIREWORKS) {
        lightTarget = backlight;
    }
    if (redraw || previewScene != nullptr) {
        light = lightTarget;
    } else if (light != lightTarget && ++lightWait >= FRAMES_PER_LIGHT_STEP) {
        lightWait = 0;
        light += light < lightTarget ? 1 : -1;
    }
    DisplayManager::setBacklight(light, previewScene != nullptr ? previewHertz : DisplayManager::BACKLIGHT_HZ);

    s.warmth = night ? max(warmth, NIGHT_WARMTH) : warmth;

    uint16_t palette[16];
    drawScene(s, buffer);
    yield();
    scenePalette(s, palette);
    push(0, palette);

    // The lower half changes rarely, so it is drawn only when something in it is different
    static State shown;
    static uint16_t shownPalette[16];
    clockPalette(s, palette);
    if (redraw || shown.minute != s.minute || shown.hour != s.hour || shown.day != s.day || shown.temp != s.temp ||
        shown.wmo != s.wmo || shown.h12 != s.h12 || shown.ms / 8000 != s.ms / 8000 || timeUpsideDown(shown) != timeUpsideDown(s) ||
        memcmp(palette, shownPalette, sizeof(palette)) != 0) {
        drawClock(s, buffer);
        yield();
        push(kZoneH, palette);
        shown = s;
        memcpy(shownPalette, palette, sizeof(palette));
    }
    redraw = false;
}

void ClockApp::begin() {
    readSettings();
    Gallery::begin();
    redraw = true;
}

void ClockApp::loop() {
    const uint32_t started = millis();
    if (pauseMs != 0) {
        if (started - pauseStartMs < pauseMs) {
            return;
        }
        pauseMs = 0;
    }

    const time_t now = time(nullptr);
    if (WiFiManager::isConnected()) {
        updateWeather(localTime(now, config.utcOffset).hour);
    } else if (fetching) {
        finishFetch("Wi-Fi is lost");
    }

    static uint32_t frameEndMs = 0;
    if (started - lastFrameMs < FRAME_MS || started - frameEndMs < REST_MS) {
        return;
    }
    lastFrameMs = started;

    const String message = messageInsteadOfClock(now);
    if (!message.isEmpty()) {
        showMessage(message);
        return;
    }
    if (!shownMessage.isEmpty()) {
        shownMessage = "";
        redraw = true;
    }

    if (buffer == nullptr) {
        buffer = static_cast<uint8_t*>(malloc(kBufBytes));
        redraw = true;
        if (buffer == nullptr) {
            showMessage("Not enough memory");
            pause(PREVIEW_MS);
            return;
        }
    }

    const uint32_t before = micros();
    endPreview();
    if (chosenPhoto >= 0 && millis() - chosenMs >= CHOSEN_PHOTO_MS) {
        chosenPhoto = -1;
    }
    const bool photoNow = previewScene == nullptr && photoTurn(now);
    if (photoNow != photoShown) {
        photoShown = photoNow;
        redraw = true;
    }
    if (photoNow) {
        demoReady = false;
        drawPhoto(now);
    } else if (demo != DEMO_OFF && (previewScene == nullptr || previewScene == &BRIGHTNESS_PREVIEW)) {
        drawDemo(now);
    } else {
        demoReady = false;
        drawFrame(now);
    }
    const uint32_t took = micros() - before;
    frameEndMs = millis();
    worstMicros = took > worstMicros ? took : worstMicros;
    if (started - measureStartMs >= MEASURE_MS) {
        reportedMicros = worstMicros;
        worstMicros = 0;
        measureStartMs = started;
    }
}

void ClockApp::pause(uint32_t ms) {
    pauseStartMs = millis();
    pauseMs = ms;
    redraw = true;
}

auto ClockApp::preview(const String& name, bool night, uint8_t nightLevel, uint8_t backlight, uint8_t warmth,
                       uint32_t hertz) -> bool {
    const Preview* found = name == BRIGHTNESS_PREVIEW.name ? &BRIGHTNESS_PREVIEW : nullptr;
    for (const Preview& scene : PREVIEWS) {
        if (name == scene.name) {
            found = &scene;
        }
    }
    if (found == nullptr) {
        return false;
    }

    previewScene = found;
    previewNight = night;
    previewLevel = nightLevel;
    previewLight = backlight;
    previewWarmth = warmth;
    previewHertz = hertz;
    previewStartMs = millis();
    redraw = true;

    return true;
}

void ClockApp::setDemo(Demo wanted) {
    demo = wanted;
    if (demo == DEMO_MATRIX) {
        matrixReset(micros());
    }
    demoReady = false;
    demoMs = millis();
    previewScene = nullptr;
    redraw = true;
}

void ClockApp::showPhoto(int number) {
    chosenPhoto = number;
    chosenMs = millis();
    previewScene = nullptr;
}

void ClockApp::startPhotos() { photosStart = time(nullptr) - config.every; }

auto ClockApp::settings() -> const ClockSettings& { return config; }

auto ClockApp::saveSettings(const ClockSettings& changed) -> bool {
    if (!changed.valid() || !writeSettings(changed)) {
        return false;
    }

    const bool moved = changed.lat != config.lat || changed.lon != config.lon || !config.hasPlace();
    config = changed;
    redraw = true;

    if (moved) {
        if (fetching) {
            finishFetch("");
        }
        hasWeather = false;
        nextFetchMs = millis();
    }

    return true;
}

auto ClockApp::status() -> Status {
    return {hasWeather, weather, (millis() - weatherMs) / 1000, problem, demo, reportedMicros};
}
