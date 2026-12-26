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

#ifndef FIRMWARE_CHECK_H
#define FIRMWARE_CHECK_H

#include <cstddef>
#include <cstdint>

/**
 * @brief Checks an uploaded firmware image while it streams in.
 *
 * Accepts only a complete ESP8266 image whose built-in CRC matches and which names this model.
 * No Arduino calls, so the same code is tested on a computer (test/native).
 *
 * Image layout: the boot loader sits at 0, the program at 0x1000. The build tools store the image length at
 * 0x1010 and a CRC-32 at 0x1014, computed with those eight bytes set to zero.
 */
class FirmwareCheck {
   public:
    enum class Result : uint8_t { OK, EMPTY, NOT_FIRMWARE, INCOMPLETE, TOO_LONG, DAMAGED, WRONG_MODEL };

    void reset() { *this = FirmwareCheck(); }

    void feed(const uint8_t* data, size_t len) {
        for (size_t i = 0; i < len; i++) {
            feedByte(data[i]);
        }
    }

    size_t size() const { return _pos; }

    /** @brief True as soon as the start of the file rules it out, so an upload can stop early */
    bool rejected() const { return _bad; }

    Result result() const {
        if (_pos == 0) return Result::EMPTY;
        if (_bad) return Result::NOT_FIRMWARE;
        if (_pos < HEADER_END || _pos < _length) return Result::INCOMPLETE;
        if (_pos > _length) return Result::TOO_LONG;
        if (_crc != _expected) return Result::DAMAGED;
        return _modelFound ? Result::OK : Result::WRONG_MODEL;
    }

    static const char* text(Result result) {
        switch (result) {
            case Result::OK:
                return "OK";
            case Result::EMPTY:
                return "No file was received";
            case Result::NOT_FIRMWARE:
                return "This is not a firmware file for this clock (unpack .zip and .gz files first)";
            case Result::INCOMPLETE:
                return "The file is incomplete";
            case Result::TOO_LONG:
                return "The file is longer than its firmware, a full memory dump cannot be used here";
            case Result::DAMAGED:
                return "The file is damaged";
            case Result::WRONG_MODEL:
                return "This firmware is for another model";
        }
        return "Unknown error";
    }

   private:
    static constexpr size_t PROGRAM_START = 0x1000;
    static constexpr size_t LENGTH_AT = 0x1010;
    static constexpr size_t CRC_AT = 0x1014;
    static constexpr size_t HEADER_END = 0x1018;
    static constexpr uint8_t IMAGE_MAGIC = 0xE9;
    static constexpr uint32_t MAX_LENGTH = 0x100000;

    size_t _pos = 0;
    uint32_t _length = 0;
    uint32_t _expected = 0;
    uint32_t _crc = 0xFFFFFFFF;
    uint8_t _matched = 0;
    bool _modelFound = false;
    bool _bad = false;

    static const char* model() { return "HelloCubic-Lite"; }  // also marks our own builds

    void feedByte(uint8_t byte) {
        if ((_pos == 0 || _pos == PROGRAM_START) && byte != IMAGE_MAGIC) {
            _bad = true;
        }

        uint8_t counted = byte;
        if (_pos >= LENGTH_AT && _pos < HEADER_END) {
            uint32_t& field = _pos < CRC_AT ? _length : _expected;
            field |= static_cast<uint32_t>(byte) << (8 * (_pos & 3));
            counted = 0;
        }

        _crc ^= static_cast<uint32_t>(counted) << 24;
        for (int bit = 0; bit < 8; bit++) {
            _crc = (_crc & 0x80000000U) != 0 ? (_crc << 1) ^ 0x04C11DB7U : _crc << 1;
        }

        // 'H' occurs only at the start of the name, so a failed match can only restart there
        const char* name = model();
        if (!_modelFound) {
            _matched = byte == static_cast<uint8_t>(name[_matched]) ? _matched + 1 : (byte == 'H' ? 1 : 0);
            _modelFound = name[_matched] == '\0';
        }

        _pos++;
        if (_pos == HEADER_END && (_length <= HEADER_END || _length > MAX_LENGTH)) {
            _bad = true;
        }
    }
};

#endif  // FIRMWARE_CHECK_H
