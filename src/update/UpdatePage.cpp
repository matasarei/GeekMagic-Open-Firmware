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

#include "update/UpdatePage.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Logger.h>

#include "boot/RescueMode.h"
#include "clock/ClockApp.h"
#include "clock/ClockData.h"
#include "config/ConfigManager.h"
#include "display/DisplayManager.h"
#include "project_version.h"
#include "update/FirmwareCheck.h"
#include "wireless/WiFiManager.h"

extern ConfigManager configManager;
extern WiFiManager* wifiManager;

static constexpr uint32_t SECTOR = 0x1000;
static constexpr uint32_t RESTART_DELAY_MS = 800;
static constexpr int HTTP_OK = 200;
static constexpr int HTTP_BAD = 400;
static constexpr int HTTP_FORBIDDEN = 403;
static constexpr const char* ORIGIN = "Origin";
static constexpr size_t MAX_SSID = 32;
static constexpr size_t MIN_PASS = 8;
static constexpr size_t MAX_PASS = 63;

static constexpr uint32_t SCREEN_PAUSE_MS = 5000;

static FirmwareCheck check;
static String uploadError;     // empty while all is well
static size_t uploadRoom = 0;  // the upload must stay below this
static bool uploadReady = false;

static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Wi-Fi and firmware - Crystal clock</title><style>
body{color-scheme:dark;accent-color:#ffb95e;font:17px/1.5 system-ui,sans-serif;background:#11171c;color:#d3dbdf;max-width:560px;margin:0 auto;padding:0 20px 30px}
.top{position:sticky;top:0;z-index:1;display:grid;grid-template-columns:1fr auto 1fr;align-items:center;margin:0 -20px;padding:8px 12px;background:#11171cf2;border-bottom:1px solid #222c34}
.top h1{font-size:18px;margin:0;color:#fff}.back{justify-self:start;display:flex;align-items:center;min-height:44px;padding:0 12px 0 4px;color:#ffb95e;text-decoration:none;border-radius:8px}.back:active{background:#222c34}
.back:before{content:"";width:10px;height:10px;margin:0 7px 0 6px;border:solid;border-width:0 0 3px 3px;transform:rotate(45deg)}
h2{color:#ffb95e;font-size:18px;margin-top:32px}label{display:block;margin:12px 0 4px}
input,button{font:inherit;width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:1px solid #3c4a54;
background:#222c34;color:inherit}button{background:#ffb95e;color:#1a1208;border:0;margin-top:14px;font-weight:600}
button:disabled{opacity:.5}#m{min-height:26px;color:#ffb95e}</style></head><body><div class="top"><a class="back" href="/">Settings</a><h1>Wi-Fi and firmware</h1></div><p>)HTML";

static const char FORMS[] PROGMEM = R"HTML(</p><h2>Update firmware</h2>
<p>Keep the clock powered until it starts again. To go back to the original, choose the saved stock file.</p>
<form id="f"><input type="file" name="firmware" accept=".bin" required aria-label="Firmware file">
<button>Update</button></form><p id="m" role="status"></p>
<h2>Wi-Fi</h2><form method="post" action="/wifi"><label for="s">Network name</label>
<input id="s" name="ssid" maxlength="32" required autocapitalize="none"><label for="p">Password</label>
<input id="p" name="pass" type="password" maxlength="63"><button>Save and restart</button></form><script>
const f=document.getElementById('f'),m=document.getElementById('m'),b=f.querySelector('button');
if(location.pathname=='/')document.querySelector('.back').style.visibility='hidden';
f.onsubmit=e=>{e.preventDefault();b.disabled=true;const x=new XMLHttpRequest();x.open('POST','/update');
x.upload.onprogress=e=>m.textContent='Sending '+Math.round(e.loaded/e.total*100)+'%';
x.onload=()=>{m.textContent=x.responseText;b.disabled=x.status==200};
x.onerror=()=>{m.textContent='The connection was lost. If the clock still works, nothing was changed.';b.disabled=false};
x.send(new FormData(f))}</script></body></html>)HTML";

static auto fromOwnPage(ESP8266WebServer& server) -> bool {
    // An empty header still holds the text of an earlier request, so ask for its length first
    return !server.hasHeader(ORIGIN) || sameOrigin(server.header(ORIGIN).c_str(), server.hostHeader().c_str());
}

auto UpdatePage::allowed(ESP8266WebServer& server) -> bool {
    if (!fromOwnPage(server)) {
        return false;
    }
    const char* token = configManager.getApiToken();

    return RescueMode::isActive() || token[0] == '\0' || server.authenticate("admin", token);
}

void UpdatePage::refuse(ESP8266WebServer& server) {
    if (fromOwnPage(server)) {
        server.requestAuthentication();
    } else {
        server.send(HTTP_FORBIDDEN, "text/plain", F("Requests from other websites are not allowed."));
    }
}

static void restartSoon() {
    delay(RESTART_DELAY_MS);  // let the answer leave first
    ESP.restart();            // NOLINT(readability-static-accessed-through-instance)
}

static void sendPage(ESP8266WebServer& server) {
    if (!UpdatePage::allowed(server)) {
        UpdatePage::refuse(server);
        return;
    }

    String info = F("Version ");
    info += PROJECT_VER_STR;
    info += RescueMode::isActive() ? F("<br>Rescue mode: the clock failed to start several times") : F("");
    info += F("<br>Free memory: ");
    info += ESP.getFreeHeap();  // NOLINT(readability-static-accessed-through-instance)
    info += F(" bytes<br>Room for an update: ");
    info += ESP.getFreeSketchSpace();  // NOLINT(readability-static-accessed-through-instance)
    info += F(" bytes");
    if (wifiManager != nullptr && wifiManager->isApMode()) {
        info += F("<br><b>");
        info += wifiManager->problem();
        info += F("</b>");
    }

    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.sendHeader("Cache-Control", "no-store");
    server.send(HTTP_OK, "text/html", "");
    server.sendContent_P(PAGE);
    server.sendContent(info);
    server.sendContent_P(FORMS);
    server.sendContent("");
}

static void failUpload(const String& reason) {
    uploadError = reason;
    Logger::error(reason.c_str(), "Update");

    if (Update.isRunning()) {
        Update.end(false);  // the upload never fills the reserved room, so this always discards it
    }
}

void UpdatePage::handleUpload(ESP8266WebServer& server) {
    HTTPUpload& upload = server.upload();

    if (upload.status == UPLOAD_FILE_START) {
        check.reset();
        uploadError = "";
        uploadReady = false;

        if (!allowed(server)) {
            uploadError = F("Not allowed: wrong password or another website");
            return;
        }

        if (Update.isRunning()) {
            Update.end(false);
        }

        ClockApp::pause(SCREEN_PAUSE_MS);
        DisplayManager::drawMessage("\1Updating\nKeep the power on", true);

        uploadRoom = (ESP.getFreeSketchSpace() - SECTOR) & ~(SECTOR - 1);  // NOLINT
        if (!Update.begin(uploadRoom, U_FLASH)) {
            failUpload(Update.getErrorString());
        }
    } else if (upload.status == UPLOAD_FILE_WRITE && uploadError.isEmpty()) {
        check.feed(upload.buf, upload.currentSize);

        if (check.rejected()) {
            failUpload(FirmwareCheck::text(FirmwareCheck::Result::NOT_FIRMWARE));
        } else if (check.size() >= uploadRoom) {
            failUpload(F("The file is too big"));
        } else if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            failUpload(Update.getErrorString());
        }
    } else if (upload.status == UPLOAD_FILE_END && uploadError.isEmpty()) {
        const FirmwareCheck::Result result = check.result();

        if (result != FirmwareCheck::Result::OK) {
            failUpload(FirmwareCheck::text(result));
        } else if (!Update.end(true)) {
            failUpload(Update.getErrorString());
        } else {
            uploadReady = true;
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        failUpload(F("The upload was interrupted"));
    }
}

void UpdatePage::handleUploadDone(ESP8266WebServer& server) {
    if (!uploadReady) {
        if (uploadError.isEmpty()) {
            uploadError = FirmwareCheck::text(FirmwareCheck::Result::EMPTY);
        }

        ClockApp::pause(SCREEN_PAUSE_MS);
        DisplayManager::drawMessage("\1Update refused\nNothing was changed", true);
        server.send(HTTP_BAD, "text/plain", uploadError + F(". Nothing was changed."));
        return;
    }

    uploadReady = false;
    RescueMode::markBootStable();  // otherwise the repaired firmware would start in rescue mode again
    server.send(HTTP_OK, "text/plain", F("File checked. The clock restarts now, keep the power on for a minute."));
    restartSoon();
}

static void handleWifi(ESP8266WebServer& server) {
    if (!UpdatePage::allowed(server)) {
        UpdatePage::refuse(server);
        return;
    }

    const String ssid = server.arg("ssid");
    const String pass = server.arg("pass");
    const bool passOk = pass.isEmpty() || (pass.length() >= MIN_PASS && pass.length() <= MAX_PASS);

    if (ssid.isEmpty() || ssid.length() > MAX_SSID || !passOk) {
        server.send(HTTP_BAD, "text/plain", F("Check the name, and use a password of 8 to 63 characters."));
        return;
    }

    configManager.setWiFi(ssid.c_str(), pass.c_str());
    if (!configManager.saveWiFi()) {
        server.send(HTTP_BAD, "text/plain", F("Could not save the network."));
        return;
    }

    RescueMode::markBootStable();
    server.send(HTTP_OK, "text/plain", F("Saved. The clock restarts and joins this network. Its screen shows the address."));
    restartSoon();
}

void UpdatePage::registerRoutes(ESP8266WebServer& server, bool atRoot) {
    server.collectHeaders(ORIGIN);

    if (atRoot) {
        server.on("/", HTTP_GET, [&server]() { sendPage(server); });
    }

    server.on("/update", HTTP_GET, [&server]() { sendPage(server); });
    server.on(
        "/update", HTTP_POST, [&server]() { handleUploadDone(server); }, [&server]() { handleUpload(server); });
    server.on("/wifi", HTTP_POST, [&server]() { handleWifi(server); });
}
