// Clock face drawing. Portable: no Arduino calls, so the Mac simulator and the
// clock run the same code. The screen is drawn as two zones of 240 x 120 that
// share one 16-colour buffer (14,400 bytes).
#pragma once
#include <stdint.h>
#ifdef ARDUINO
#include <pgmspace.h>
#define FLASH_DATA PROGMEM
#define FLASH_BYTE(p) pgm_read_byte(p)
#else
#define FLASH_DATA
#define FLASH_BYTE(p) (*(p))
#endif

struct Glyph { uint16_t code; uint8_t w; uint16_t off; };
struct Font { const uint8_t* data; const Glyph* glyphs; uint8_t count, h; uint16_t packed; };      // packed: bytes of data if every glyph is packed by itself, or 0

const int kW = 240, kZoneH = 120, kBufBytes = kW * kZoneH / 2;

const uint8_t kNoWeather = 255;    // State::wmo while the weather is unknown

enum Holiday : uint8_t { HOLIDAY_AUTO, HOLIDAY_OFF, HOLIDAY_TREE, HOLIDAY_FIREWORKS, HOLIDAY_PROGRAMMER, HOLIDAY_PI, HOLIDAY_SABERS,
  HOLIDAY_PUMPKIN, HOLIDAY_HEARTS, HOLIDAY_ROCKET, HOLIDAY_FLOWERS, HOLIDAY_EGGS, HOLIDAY_CAKE, HOLIDAY_FOOLS,
  HOLIDAY_METEORS, HOLIDAY_CAT, HOLIDAY_GLOBE, HOLIDAY_BOOT, HOLIDAY_BEER, HOLIDAY_DRAGON, HOLIDAY_BELLS, HOLIDAY_COUNT };
enum EasterKind : uint8_t { EASTER_WESTERN = 1, EASTER_ORTHODOX = 2, EASTER_BOTH = 3 };

struct State {
  uint32_t ms;                       // animation time
  int16_t year; uint8_t month, day, hour, minute;
  int8_t temp; uint8_t wmo; uint8_t wind;   // Celsius, WMO weather code or kNoWeather, km/h
  bool isDay, event, h12;
  Holiday holiday;
  uint8_t easter;                    // EasterKind, also for Christmas; 0 without church holidays
  bool birthday;                     // today is one of the user's own dates
  uint8_t level;                     // picture brightness 0..255; the backlight is never dimmed
  uint8_t warmth;                    // 0 neutral .. 100 candle light
};

int moonPhase(const State&);         // 0..999: 0 new, 250 first quarter, 500 full, 750 last quarter
Holiday activeHoliday(const State&); // resolves HOLIDAY_AUTO by date and time
bool timeUpsideDown(const State&);              // the joke of 1 April, a few seconds in every minute
int easterDay(int year, bool orthodox);       // days after 31 March of that year, 1900..2099 for the orthodox one
void drawScene(const State&, uint8_t* buf);   // top zone, redrawn every frame
void drawClock(const State&, uint8_t* buf);   // bottom zone, redrawn when its text changes
void scenePalette(const State&, uint16_t out[16]);   // RGB565
void clockPalette(const State&, uint16_t out[16]);
unsigned fontBytes();
