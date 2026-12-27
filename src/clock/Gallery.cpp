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

#include "clock/Gallery.h"

#include <LittleFS.h>
#include <bitset>
#include <vector>

#include "clock/ClockApp.h"
#include "clock/gallery_page.h"
#include "display/DisplayManager.h"
#include "display/ScreenFeed.h"
#include "update/UpdatePage.h"

static constexpr const char* FOLDER = "/photos";
static constexpr const char* NEW_NAME = "/photos/new";
static constexpr size_t KEEP_FREE = 100 * 1024;  // for the settings, and so that the storage does not get slow
static constexpr int HTTP_OK = 200;
static constexpr int HTTP_BAD = 400;
static constexpr int HTTP_MISSING = 404;

static std::bitset<Gallery::MOST> present;
static std::bitset<Gallery::MOST> seen;
static int last = -1;

static File upload;
static size_t uploadBytes = 0;
static const char* uploadError = nullptr;

static auto pathOf(int number) -> String { return String(FOLDER) + '/' + number + F(".jpg"); }

static auto readFile(void* from, uint8_t* to, int bytes) -> int { return static_cast<File*>(from)->read(to, bytes); }

static auto freeBytes(FSInfo& info) -> size_t {
    info = {};
    if (!LittleFS.info(info) || info.totalBytes < info.usedBytes + KEEP_FREE) {
        return 0;
    }
    return info.totalBytes - info.usedBytes - KEEP_FREE;
}

void Gallery::begin() {
    LittleFS.remove(NEW_NAME);  // left over if the power went off during an upload
    Dir dir = LittleFS.openDir(FOLDER);
    while (dir.next()) {
        const int number = static_cast<int>(dir.fileName().toInt());
        if (number >= 0 && number < MOST && dir.fileName() == String(number) + F(".jpg")) {
            present.set(number);
        }
    }
}

auto Gallery::count() -> int { return static_cast<int>(present.count()); }

auto Gallery::next() -> int {
    if (present.none()) {
        return -1;
    }
    if ((present & ~seen).none()) {
        seen.reset();
        if (last >= 0 && count() > 1) {
            seen.set(last);  // not the same one twice in a row
        }
    }
    const std::bitset<MOST> waiting = present & ~seen;
    int skip = static_cast<int>(random(static_cast<long>(waiting.count())));
    for (int i = 0; i < MOST; i++) {
        if (waiting[i] && skip-- == 0) {
            seen.set(i);
            last = i;
            return i;
        }
    }

    return -1;
}

auto Gallery::draw(int number, Photo& memory, uint8_t level) -> bool {
    File file = LittleFS.open(pathOf(number), "r");
    if (!file || !photoOpen(memory, readFile, &file, level)) {
        return false;
    }

    auto* gfx = static_cast<Arduino_TFT*>(DisplayManager::getGfx());
    int y = 0;
    gfx->startWrite();
    gfx->writeAddrWindow(0, 0, kPhotoW, kPhotoW);
    for (int rows = photoBand(memory); rows > 0; rows = photoBand(memory)) {
        for (int row = 0; row < rows; row++, y++) {
            uint16_t* line = memory.lines[y & 1];
            photoLine(memory, row, line);
            ScreenFeed::start(line);
        }
        yield();
    }
    ScreenFeed::finish();
    gfx->endWrite();

    return y == kPhotoW;
}

static auto locked(ESP8266WebServer& server) -> bool {
    if (UpdatePage::allowed(server)) {
        return false;
    }
    UpdatePage::refuse(server);

    return true;
}

static auto wantedPhoto(ESP8266WebServer& server) -> int {
    const String text = server.arg("n");
    const int number = static_cast<int>(text.toInt());
    return !text.isEmpty() && number >= 0 && number < Gallery::MOST && present[number] ? number : -1;
}

static void sendList(ESP8266WebServer& server) {
    if (locked(server)) {
        return;
    }

    String json;
    json.reserve(80 + Gallery::count() * 12);
    json += F("{\"show\":");
    json += ClockApp::settings().show;
    json += F(",\"demo\":");
    json += static_cast<int>(ClockApp::status().demo);
    json += F(",\"most\":");
    json += Gallery::MOST;
    json += F(",\"free\":");
    FSInfo storage;
    json += freeBytes(storage);
    json += F(",\"total\":");
    json += storage.totalBytes;
    json += F(",\"photos\":[");
    bool first = true;
    Dir dir = LittleFS.openDir(FOLDER);
    while (dir.next()) {
        const int number = static_cast<int>(dir.fileName().toInt());
        if (number < 0 || number >= Gallery::MOST || !present[number] || !dir.fileName().endsWith(F(".jpg"))) {
            continue;
        }
        json += first ? "[" : ",[";
        json += number;
        json += ',';
        json += dir.fileSize();
        json += ']';
        first = false;
    }
    json += F("]}");
    server.sendHeader("Cache-Control", "no-store");
    server.send(HTTP_OK, "application/json", json);
}

static void sendPhoto(ESP8266WebServer& server) {
    if (locked(server)) {
        return;
    }
    const int number = wantedPhoto(server);
    File file = number < 0 ? File() : LittleFS.open(pathOf(number), "r");
    if (!file) {
        server.send(HTTP_MISSING, "text/plain", F("This photo is gone."));
        return;
    }
    server.sendHeader("Cache-Control", "max-age=86400");  // the page adds the size to the address, so a new photo is loaded
    server.streamFile(file, F("image/jpeg"));
}

/**
 * @brief Whether the file is a JPEG that photo.cpp can show: 240 x 240, baseline, three colours
 */
static auto fits(File& file) -> bool {
    uint8_t part[10];
    if (file.read(part, 2) != 2 || part[0] != 0xFF || part[1] != 0xD8) {
        return false;
    }
    while (file.read(part, 4) == 4 && part[0] == 0xFF) {
        const int length = part[2] << 8 | part[3];
        if (part[1] == 0xC0) {
            return file.read(part, 6) == 6 && (part[1] << 8 | part[2]) == kPhotoW && (part[3] << 8 | part[4]) == kPhotoW &&
                   part[5] == 3;
        }
        if (length < 2 || part[1] == 0xDA || !file.seek(length - 2, SeekCur)) {
            return false;
        }
    }

    return false;
}

static void receive(ESP8266WebServer& server) {
    HTTPUpload& part = server.upload();
    if (part.status == UPLOAD_FILE_START) {
        uploadBytes = 0;
        uploadError = nullptr;
        FSInfo storage;
        if (!UpdatePage::allowed(server)) {
            uploadError = "Not allowed.";
        } else if (present.all()) {
            uploadError = "The gallery is full. Remove a photo first.";
        } else if (freeBytes(storage) < kPhotoBytes) {
            uploadError = "The storage is full. Remove a photo first.";
        } else {
            upload = LittleFS.open(NEW_NAME, "w");
            uploadError = upload ? nullptr : "The clock could not save the photo.";
        }
    } else if (part.status == UPLOAD_FILE_WRITE && uploadError == nullptr) {
        uploadBytes += part.currentSize;
        if (uploadBytes > static_cast<size_t>(kPhotoBytes)) {
            uploadError = "This photo is too large.";
        } else if (upload.write(part.buf, part.currentSize) != part.currentSize) {
            uploadError = "The clock could not save the photo.";
        }
    } else if (part.status == UPLOAD_FILE_ABORTED) {
        uploadError = "The upload was interrupted.";
        upload.close();
        LittleFS.remove(NEW_NAME);
    } else if (part.status == UPLOAD_FILE_END) {
        upload.close();
    }
}

static void finishUpload(ESP8266WebServer& server) {
    if (locked(server)) {
        return;
    }
    int number = 0;
    while (number < Gallery::MOST && present[number]) {
        number++;
    }
    if (uploadError == nullptr) {
        File file = LittleFS.open(NEW_NAME, "r");
        const bool good = file && uploadBytes > 0 && fits(file);
        file.close();
        if (!good) {
            uploadError = "This is not a photo for the clock.";
        } else if (number == Gallery::MOST || !LittleFS.rename(NEW_NAME, pathOf(number))) {
            uploadError = "The clock could not save the photo.";
        }
    }
    uploadBytes = 0;
    if (uploadError != nullptr) {
        LittleFS.remove(NEW_NAME);
        server.send(HTTP_BAD, "text/plain", uploadError);
        return;
    }
    present.set(number);
    seen.reset(number);
    server.send(HTTP_OK, "text/plain", String(number));
}

/**
 * @brief Lists the GIFs that the stock firmware left behind, or removes them
 *
 * Only on request: they are of no use here, but somebody may want to go back to the stock firmware. Its other files
 * stay in any case.
 */
static void oldGifs(ESP8266WebServer& server, bool remove) {
    if (locked(server)) {
        return;
    }
    String text;
    for (const char* folder : {"/image", "/gif"}) {
        std::vector<String> names;  // first the names: the folder must not change while it is read
        Dir dir = LittleFS.openDir(folder);
        while (dir.next()) {
            if (dir.isFile() && dir.fileName().endsWith(F(".gif"))) {
                names.push_back(String(folder) + '/' + dir.fileName());
                text += String(dir.fileSize()) + ' ' + names.back() + '\n';
            }
        }
        for (const String& name : names) {
            if (remove && !LittleFS.remove(name)) {
                text += "not removed: " + name + '\n';
            }
            yield();
        }
    }
    server.send(HTTP_OK, "text/plain", text);
}

void Gallery::registerRoutes(ESP8266WebServer& server) {
    server.on("/gifs", HTTP_GET, [&server]() { oldGifs(server, false); });
    server.on("/gifs", HTTP_POST, [&server]() { oldGifs(server, server.arg("do") == "remove"); });
    server.on("/gallery", HTTP_GET, [&server]() {
        if (!locked(server)) {
            server.sendHeader("Content-Encoding", "gzip");
            server.send_P(HTTP_OK, "text/html", reinterpret_cast<PGM_P>(GALLERY_PAGE), sizeof(GALLERY_PAGE));
        }
    });
    server.on("/gallery", HTTP_POST, [&server]() {
        if (locked(server)) {
            return;
        }
        const String show = server.arg("show");
        ClockSettings changed = ClockApp::settings();
        changed.show = static_cast<uint8_t>(show[0] - '0');
        if (server.hasArg("every")) {
            changed.every = static_cast<uint16_t>(constrain(server.arg("every").toInt(), 0L, 65535L));
        }
        const bool good = show.length() == 1 && ClockApp::saveSettings(changed);
        if (good) {
            ClockApp::startPhotos();
        }
        server.send(good ? HTTP_OK : HTTP_BAD, "text/plain", good ? F("Saved.") : F("The clock could not save this."));
    });
    server.on("/photos", HTTP_GET, [&server]() { sendList(server); });
    server.on("/photos", HTTP_POST, [&server]() { finishUpload(server); }, [&server]() { receive(server); });
    server.on("/photo", HTTP_GET, [&server]() { sendPhoto(server); });
    server.on("/photo", HTTP_POST, [&server]() {
        if (locked(server)) {
            return;
        }
        const int number = wantedPhoto(server);
        bool good = number >= 0;
        if (good && server.arg("do") == "remove") {
            good = LittleFS.remove(pathOf(number));
            if (good) {
                present.reset(number);
                seen.reset(number);
            }
        } else if (good) {
            ClockApp::showPhoto(number);
        }
        server.send(good ? HTTP_OK : HTTP_MISSING, "text/plain", good ? F("OK") : F("This photo is gone."));
    });
}
