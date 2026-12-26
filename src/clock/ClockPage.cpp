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
#include "display/DisplayManager.h"
#include "project_version.h"
#include "update/UpdatePage.h"
#include "wireless/WiFiManager.h"

static constexpr int HTTP_OK = 200;
static constexpr int HTTP_BAD = 400;
static constexpr int HTTP_FAILED = 500;

static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Crystal clock</title><style>
body{font:17px/1.5 system-ui,sans-serif;background:#11171c;color:#d3dbdf;max-width:460px;margin:0 auto;padding:20px}
h1{color:#fff;font-size:24px;margin-bottom:0}h2{color:#ffb95e;font-size:18px;margin-top:32px}
label{display:block;margin:14px 0 4px}input,button,select{font:inherit;box-sizing:border-box;padding:10px;border-radius:8px;
border:1px solid #3c4a54;background:#222c34;color:inherit}input{width:100%}input[type=range]{padding:0}
input[type=checkbox]{width:20px;height:20px;margin:0 10px 0 0;vertical-align:-3px}button{cursor:pointer}
.go{background:#ffb95e;color:#1a1208;border:0;font-weight:600;width:100%;margin-top:20px}.row{display:flex;gap:10px}
.row>*{flex:1}#r button{display:block;width:100%;text-align:left;margin-top:6px}#p{display:flex;flex-wrap:wrap;gap:8px}
#m{min-height:26px;color:#ffb95e}a{color:#8cc8ee}small{color:#9aa7ae}
</style></head><body><h1>Crystal clock</h1><p id="now">Loading...</p>
<form id="f"><h2>City</h2><div class="row"><input id="q" aria-label="City" placeholder="Type a city" autocomplete="off">
<button type="button" id="s" style="flex:0 0 auto">Search</button></div><div id="r"></div>
<p>Chosen: <b id="c">none</b></p>
<h2>Day</h2><label for="db">Backlight by day: <b id="dv"></b></label>
<input type="range" id="db" min="10" max="100" step="5">
<label for="wa">Warm colours: <b id="wv"></b></label><input type="range" id="wa" min="0" max="100" step="5">
<h2>Night</h2><div class="row"><div><label for="ns">From</label><input type="time" id="ns" required></div>
<div><label for="ne">To</label><input type="time" id="ne" required></div></div>
<label for="nl">Colours at night: <b id="nv"></b></label><input type="range" id="nl" min="5" max="100" step="5">
<label for="nb">Backlight at night: <b id="bv"></b></label><input type="range" id="nb" min="10" max="100" step="5">
<small>Move a slider and the clock shows it for 8 seconds. Press Save to keep it. New Year is never dimmed.</small><h2>Clock</h2><label><input type="checkbox" id="hh">12-hour time</label>
<label><input type="checkbox" id="ho">Holiday animations</label>
<small>Christmas tree from 20 December to 6 January, with the weather for 20 seconds in between. Fireworks at New Year.</small>
<button class="go">Save</button><p id="m" role="status"></p></form>
<h2>Demo mode</h2><div class="row"><select id="mz" aria-label="Demo"><option value="0">Matrix<option value="1">Fire<option value="2">Earth<option value="3">Game of Life</select><button id="mx">Start</button></div>
<small>Fills the screen until you stop it or restart the clock. The Earth has day and night when you do. Your day and night brightness apply.</small>
<h2>Try a scene</h2><label><input type="checkbox" id="pn">As at night</label><div id="p"></div>
<h2>More</h2><p><a href="/update">Wi-Fi and firmware</a></p><p><small id="i"></small></p><script>
const $=i=>document.getElementById(i),hm=m=>String(m/60|0).padStart(2,0)+':'+String(m%60).padStart(2,0);let place=null;
const say=t=>$('m').textContent=t,post=(u,d)=>fetch(u,{method:'POST',body:new URLSearchParams(d)});
const level=()=>{$('nv').textContent=$('nl').value+'%';$('bv').textContent=$('nb').value+'%';$('dv').textContent=$('db').value+'%';$('wv').textContent=$('wa').value+'%'};
const show=(scene,night)=>post('/preview',{scene,night,level:$('nl').value,light:$(night?'nb':'db').value,warmth:$('wa').value}).catch(()=>say('The clock does not answer.'));
$('nl').oninput=$('nb').oninput=$('db').oninput=$('wa').oninput=level;$('db').onchange=$('wa').onchange=()=>show('now',0);$('nl').onchange=$('nb').onchange=()=>show('now',1);
function status(d){const w=d.weather;$('now').textContent=!d.place?'Choose your city to start the clock.':
w?`${w.temp}°C outside, updated ${Math.round(w.age/60)} min ago`:'Waiting for the weather';
demo=d.demo>=0;if(demo)$('mz').value=d.demo;$('mx').textContent=demo?'Stop':'Start';
if(d.problem)$('now').textContent+='. '+d.problem+'.';
$('i').textContent=`Version ${d.version}. Free memory ${d.free} bytes, largest piece ${d.largest}. Frame ${d.frame} ms. Wi-Fi signal ${d.signal} dBm, lost ${d.wifiDrops} times. Last start: ${d.restart}.`}
async function load(all){const d=await(await fetch('/clock.json')).json();status(d);if(!all)return;
$('c').textContent=d.place||'none';$('ns').value=hm(d.nightStart);$('ne').value=hm(d.nightEnd);$('nl').value=d.nightLevel;$('nb').value=d.nightLight;$('db').value=d.dayLight;$('wa').value=d.warmth;
$('hh').checked=d.h12;$('ho').checked=d.holidays;level()}
async function search(){const q=$('q').value.trim();if(q.length<2)return;$('r').textContent='Searching...';try{
const d=await(await fetch('https://geocoding-api.open-meteo.com/v1/search?count=6&name='+encodeURIComponent(q))).json();
$('r').textContent=d.results?'':'Nothing found. Try the English name.';(d.results||[]).forEach(x=>{
const b=document.createElement('button');b.type='button';b.textContent=[x.name,x.admin1,x.country].filter(Boolean).join(', ');
b.onclick=()=>{place={name:x.name,lat:x.latitude,lon:x.longitude};$('c').textContent=b.textContent;$('r').textContent='';
say('Press Save to use this city.')};$('r').append(b)})}
catch(e){$('r').textContent='No internet on this phone or computer. Connect it to your home Wi-Fi first.'}}
$('s').onclick=search;$('q').onkeydown=e=>{if(e.key=='Enter'){e.preventDefault();search()}};
$('f').onsubmit=async e=>{e.preventDefault();const d={from:$('ns').value,to:$('ne').value,level:$('nl').value,light:$('nb').value,day:$('db').value,warmth:$('wa').value,
h12:+$('hh').checked,holidays:+$('ho').checked};if(place)Object.assign(d,{place:place.name,lat:place.lat,lon:place.lon,
offset:-new Date().getTimezoneOffset()*60});
try{const r=await post('/clock',d);say(await r.text());if(r.ok)place=null}catch(e){say('The clock does not answer.')}};
let demo=false;const run=on=>post('/demo',{show:on?$('mz').value:-1}).then(()=>{demo=on;$('mx').textContent=on?'Stop':'Start'}).catch(()=>say('The clock does not answer.'));
$('mx').onclick=()=>run(!demo);$('mz').onchange=()=>{if(demo)run(true)};
[['tree','Tree'],['fireworks','Fireworks'],['clear','Clear'],['clouds','Clouds'],['rain','Rain'],['snow','Snow'],['fog','Fog'],
['storm','Storm']].forEach(([n,t])=>{const b=document.createElement('button');b.textContent=t;
b.onclick=()=>show(n,+$('pn').checked);$('p').append(b)});
load(1).catch(()=>$('now').textContent='The clock does not answer.');setInterval(()=>load(0).catch(()=>{}),5000)
</script></body></html>)HTML";

static auto locked(ESP8266WebServer& server) -> bool {
    if (UpdatePage::allowed(server)) {
        return false;
    }
    server.requestAuthentication();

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

/**
 * @brief Read a whole decimal number, false if the text is anything else
 */
static auto readNumber(const String& text, double& out) -> bool {
    char* end = nullptr;
    out = strtod(text.c_str(), &end);

    return !text.isEmpty() && end == text.c_str() + text.length();
}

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

void ClockPage::registerRoutes(ESP8266WebServer& server, bool atRoot) {
    const auto page = [&server]() {
        if (!locked(server)) {
            server.send_P(HTTP_OK, "text/html", PAGE);
        }
    };

    if (atRoot) {
        server.on("/", HTTP_GET, page);
    }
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
