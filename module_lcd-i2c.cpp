// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Samuil Germanovich Arkanum (https://t.me/Arcanum7)
#include "core_web/FSWebServerLib.h"

#include "core_json/core_json.h"

#include "module_lcd-i2c.h"
#include "common/common.h"
#include "module_lcd-i2c_version.h"
#include "core_sys/eertos.h"
#include "version.h"

// Uptime из millis() (ранее брали у NTPClientLib).
static String lcdUptimeString() {
    uint32_t s = millis() / 1000UL;
    uint32_t d = s / 86400UL; s %= 86400UL;
    uint32_t h = s / 3600UL;  s %= 3600UL;
    uint32_t m = s / 60UL;    s %= 60UL;
    char buf[24];
    if (d > 0) { snprintf(buf, sizeof(buf), "%ud %02u:%02u:%02u", (unsigned)d, (unsigned)h, (unsigned)m, (unsigned)s); }
    else       { snprintf(buf, sizeof(buf), "%02u:%02u:%02u", (unsigned)h, (unsigned)m, (unsigned)s); }
    return String(buf);
}

CLASS_MODULE_I2C_LCD module_lcd_i2c;
CLASS_MODULE_I2C_LCD::CLASS_MODULE_I2C_LCD() { _lcd = NULL; }

#if defined(ESP32)
void CLASS_MODULE_I2C_LCD::setFs(fs::LittleFSFS* fs)
#elif defined(ESP8266)
void CLASS_MODULE_I2C_LCD::setFs(FS* fs)
#endif
{
    _fs = fs;
}

// ============================================================
// begin()
// ============================================================
void CLASS_MODULE_I2C_LCD::begin() {
    DEBUGLCD("%s\r\n", __FUNCTION__);

    defaultConfigLcd();
    bool cfgLoaded = load_config();

    if (!cfgLoaded && _displayLines[0].isEmpty()) {
        _config.cols = 8;
        _config.rows = 1;
        _displayLines[0] = String(BUILD_ENV);
    }

    _initDisplay();

    SetTimerTask(_lcdUpdateTask, 1000);
}

void CLASS_MODULE_I2C_LCD::begin(ModContext& ctx) {
    _fs = ctx.fs;
    begin();
}

// ============================================================
// web_Init()
// ============================================================
void CLASS_MODULE_I2C_LCD::web_Init() {
    DEBUGLCD("%s\r\n", __FUNCTION__);

    ESPHTTPServer.on("/lcd-i2c/info", HTTP_GET, [this](AsyncWebServerRequest *request) {
        if (!ESPHTTPServer.checkAuth(request)) { return request->requestAuthentication(); }
        this->handleInfo(request);
    });

    ESPHTTPServer.on("/lcd-i2c/save_content", HTTP_POST, [this](AsyncWebServerRequest *request) {
        if (!ESPHTTPServer.checkAuth(request)) { return request->requestAuthentication(); }
        this->handleSaveContent(request);
    });

    ESPHTTPServer.on("/lcd-i2c/save_config", HTTP_POST, [this](AsyncWebServerRequest *request) {
        if (!ESPHTTPServer.checkAuth(request)) { return request->requestAuthentication(); }
        this->handleSaveConfig(request);
    });

    ESPHTTPServer.on("/lcd-i2c/sysinfo", HTTP_GET, [this](AsyncWebServerRequest *request) {
        if (!ESPHTTPServer.checkAuth(request)) { return request->requestAuthentication(); }
        this->handleSysInfo(request);
    });

    ESPHTTPServer.on("/lcd-i2c/backlight", HTTP_POST, [this](AsyncWebServerRequest *request) {
        if (!ESPHTTPServer.checkAuth(request)) { return request->requestAuthentication(); }
        if (request->hasArg("backlight")) {
            _config.backlight = (request->arg("backlight") == "true");
            save_config();
            if (_lcd) {
                if (_config.backlight) { _lcd->backlight(); } else { _lcd->noBacklight(); }
            }
        }
        request->send(200, "text/plain", "OK");
    });

    ESPHTTPServer.on("/lcd-i2c/ver", HTTP_GET, [this](AsyncWebServerRequest *request) {
        this->html_ver_get(request);
    });
}

// ============================================================
// Веб-обработчики
// ============================================================
void CLASS_MODULE_I2C_LCD::handleInfo(AsyncWebServerRequest *request) {
    DEBUGLCD("%s\r\n", __FUNCTION__);
    String values = "";
    values += "trgt|"   + String(BUILD_ENV)                              + "|div\n";
    values += "verfw|"  + String(FIRMWARE_VERSION)                       + "|div\n";
    values += "verfs|"  + ESPHTTPServer.getFsVersionStr()                + "|div\n";
    values += "verm|"   + getVersionStr()                                + "|div\n";
    values += "uptime|" + lcdUptimeString()                              + "|div\n";
    values += "i2cAddr|" + String(_config.i2cAddr, HEX)                  + "|input\n";
    values += "cols|"   + String(_config.cols)                           + "|input\n";
    values += "rows|"   + String(_config.rows)                           + "|input\n";
    values += "backlight|" + String(_config.backlight ? "checked" : "")  + "|chk\n";

    for (uint8_t r = 0; r < LCD_I2C_MAX_ROWS; r++) {
        String id = "line" + String(r);
        values += id + "|" + _displayLines[r] + "|input\n";
    }

    request->send(200, "text/plain", values);
}

void CLASS_MODULE_I2C_LCD::handleSysInfo(AsyncWebServerRequest *request) {
    DEBUGLCD("%s\r\n", __FUNCTION__);
    String values = "";
    values += "trgt|"   + String(BUILD_ENV)        + "|div\n";
    values += "verfw|"  + String(FIRMWARE_VERSION) + "|div\n";
    values += "verfs|"  + ESPHTTPServer.getFsVersionStr() + "|div\n";
    values += "verm|"   + getVersionStr()          + "|div\n";
    values += "uptime|" + lcdUptimeString()        + "|div\n";
    request->send(200, "text/plain", values);
}

void CLASS_MODULE_I2C_LCD::handleSaveContent(AsyncWebServerRequest *request) {
    DEBUGLCD("%s\r\n", __FUNCTION__);

    if (request->args() > 0) {
        for (uint8_t i = 0; i < request->args(); i++) {
            DEBUGLCD("Arg %d: %s %s\r\n", i, request->argName(i).c_str(), request->arg(i).c_str());

            for (uint8_t r = 0; r < LCD_I2C_MAX_ROWS; r++) {
                String id = "line" + String(r);
                if (request->argName(i) == id) {
                    _displayLines[r] = urldecode(request->arg(i));
                    break;
                }
            }
        }

        save_config();
        _applyLines();
        request->send(200, "text/plain", "OK");
    }
}

void CLASS_MODULE_I2C_LCD::handleSaveConfig(AsyncWebServerRequest *request) {
    DEBUGLCD("%s\r\n", __FUNCTION__);

    if (request->args() > 0) {
        for (uint8_t i = 0; i < request->args(); i++) {
            DEBUGLCD("Arg %d: %s %s\r\n", i, request->argName(i).c_str(), request->arg(i).c_str());

            if (request->argName(i) == "i2cAddr") {
                _config.i2cAddr = (uint8_t)strtol(request->arg(i).c_str(), NULL, 16);
                continue;
            }
            if (request->argName(i) == "cols") {
                _config.cols = (uint8_t)request->arg(i).toInt();
                continue;
            }
            if (request->argName(i) == "rows") {
                uint8_t newRows = (uint8_t)request->arg(i).toInt();
                if (newRows > LCD_I2C_MAX_ROWS) { newRows = LCD_I2C_MAX_ROWS; }
                _config.rows = newRows;
                continue;
            }
            if (request->argName(i) == "backlight") {
                _config.backlight = (request->arg(i) == "true");
                continue;
            }
        }

        save_config();
        _initDisplay();
        request->send(200, "text/plain", "OK");
    }
}

// ============================================================
// Конфиг
// ============================================================
void CLASS_MODULE_I2C_LCD::defaultConfigLcd() {
    _config.i2cAddr    = 0x27;
    _config.cols       = 8;
    _config.rows       = 1;
    _config.backlight  = true;

    for (uint8_t r = 0; r < LCD_I2C_MAX_ROWS; r++) {
        _displayLines[r] = "";
    }
}

bool CLASS_MODULE_I2C_LCD::load_config() {
    DEBUGLCD("%s\r\n", __FUNCTION__);
    JsonDocument doc;
    if (core_json.jsonFileLoadDoc(CONFIG_FILE_LCD_I2C, doc) == false) { return false; }

    _config.i2cAddr   = doc["i2cAddr"].as<uint8_t>();
    _config.cols      = doc["cols"].as<uint8_t>();
    _config.rows      = doc["rows"].as<uint8_t>();
    _config.backlight = doc["backlight"].as<bool>();

    if (_config.rows > LCD_I2C_MAX_ROWS) { _config.rows = LCD_I2C_MAX_ROWS; }

    if (doc["display_lines"].is<JsonArray>()) {
        JsonArray arr = doc["display_lines"].as<JsonArray>();
        for (uint8_t r = 0; r < LCD_I2C_MAX_ROWS; r++) {
            if (r < arr.size()) {
                _displayLines[r] = arr[r].as<String>();
            } else {
                _displayLines[r] = "";
            }
        }
    }

    DEBUGLCD("i2cAddr: 0x%02X, cols: %d, rows: %d, backlight: %d\r\n",
             _config.i2cAddr, _config.cols, _config.rows, _config.backlight);

    return true;
}

bool CLASS_MODULE_I2C_LCD::save_config() {
    DEBUGLCD("%s\r\n", __FUNCTION__);
    JsonDocument doc;
    core_json.jsonFileLoadDoc(CONFIG_FILE_LCD_I2C, doc);
    doc["i2cAddr"]   = _config.i2cAddr;
    doc["cols"]      = _config.cols;
    doc["rows"]      = _config.rows;
    doc["backlight"] = _config.backlight;

    JsonArray arr = doc["display_lines"].to<JsonArray>();
    arr.clear();
    for (uint8_t r = 0; r < LCD_I2C_MAX_ROWS; r++) {
        arr.add(_displayLines[r]);
    }

    return core_json.jsonFileSaveDoc(CONFIG_FILE_LCD_I2C, doc);
}
// ============================================================
// Версионные методы
// ============================================================

String CLASS_MODULE_I2C_LCD::getVersionStr() {
    return String(MODULE_LCD_I2C_VERSION);
}

String CLASS_MODULE_I2C_LCD::getGeneratedTime() {
    return String(MODULE_LCD_I2C_GENERATED_TIME);
}

String CLASS_MODULE_I2C_LCD::getCommitDateStr() {
    return String(MODULE_LCD_I2C_COMMIT_DATE_STR);
}

void CLASS_MODULE_I2C_LCD::html_ver_get(AsyncWebServerRequest *request) {
    DEBUGLCD("%s\r\n", __FUNCTION__);
    String values = "";
    values += "lcdi2cversion|" + getVersionStr()    + "|div\n";
    values += "lcdi2cgentime|" + getGeneratedTime() + "|div\n";
    values += "lcdi2cgendate|" + getCommitDateStr() + "|div\n";
    request->send(200, "text/plain", values);
}

