#include "scene.h"
#include "fonts.h"
#include "planet.h"
#include "unpack.h"

unsigned fontBytes() { return kFontBytes; }

namespace {
enum Col : uint8_t { BLACK, WHITE, CLOUD1, CLOUD2, CLOUD3, SUN, ORANGE, BLUE, MOON1, MOON2, MOON3, GREEN, DGREEN, RED, BROWN, PINK };
const uint8_t kPal[16][3] = {{0,0,0},{244,247,245},{196,212,222},{142,163,177},{84,102,115},{255,201,74},{255,146,46},{88,185,234},
  {240,230,200},{198,188,158},{38,42,46},{52,176,98},{24,112,62},{255,59,48},{138,90,52},{240,130,190}};

uint8_t* B;
bool under = false;                                    // true: only paint where it is still black, so behind the picture
inline void px(int x, int y, uint8_t c) {
  if ((unsigned)x >= (unsigned)kW || (unsigned)y >= (unsigned)kZoneH) return;
  uint8_t& b = B[(y * kW + x) >> 1];
  if (under && (b >> (x & 1) * 4 & 15)) return;
  b = (x & 1) ? (uint8_t)((b & 0x0F) | (c << 4)) : (uint8_t)((b & 0xF0) | c);
}
void clear() { __builtin_memset(B, 0, kBufBytes); }
void span(int x0, int x1, int y, uint8_t c) {
  if ((unsigned)y >= (unsigned)kZoneH) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= kW) x1 = kW - 1;
  if (x0 > x1) return;
  if (under) { while (x0 <= x1) px(x0++, y, c); return; }
  if (x0 & 1) px(x0++, y, c);
  if (x0 <= x1 && !(x1 & 1)) px(x1--, y, c);
  if (x0 < x1) __builtin_memset(B + ((y * kW + x0) >> 1), c | c << 4, (x1 - x0 + 1) >> 1);
}
void rect(int x, int y, int w, int h, uint8_t c) { for (int j = 0; j < h; j++) span(x, x + w - 1, y + j, c); }
int isqrt(int v) { int r = 0; for (int b = 128; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
void disc(int cx, int cy, int r, uint8_t c) {
  for (int y = -r; y <= r; y++) { int w = isqrt(r * r + r - y * y > 0 ? r * r + r - y * y : 0); span(cx - w, cx + w, cy + y, c); }
}
void line(int x0, int y0, int x1, int y1, int r, uint8_t c) {
  int dx = x1 - x0, dy = y1 - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
  if (!n) n = 1;
  for (int i = 0; i <= n; i++) { int x = x0 + dx * i / n, y = y0 + dy * i / n; if (r) disc(x, y, r, c); else { px(x, y, c); px(x + 1, y, c); } }
}
uint32_t rnd(uint32_t n) { n = (n ^ 61) ^ (n >> 16); n *= 9; n ^= n >> 4; n *= 0x27d4eb2d; return n ^ (n >> 15); }
// Quarter sine table, amplitude 256, 256 steps per turn.
const int16_t kSin[65] = {0,6,13,19,25,31,38,44,50,56,62,68,74,80,86,92,98,104,109,115,121,126,132,137,142,147,152,157,162,167,172,177,181,185,190,194,198,202,206,209,213,216,220,223,226,229,231,234,237,239,241,243,245,247,248,250,251,252,253,254,255,255,256,256,256};
int sin8(int a) { a &= 255; if (a < 64) return kSin[a]; if (a < 128) return kSin[128 - a]; if (a < 192) return -kSin[a - 128]; return -kSin[256 - a]; }
int cos8(int a) { return sin8(a + 64); }

void sun(int cx, int cy, int r, uint32_t ms) {
  int turn = (ms / 90) & 255;
  for (int i = 0; i < 10; i++) {
    int a = turn + i * 256 / 10, in = r + 7, out = r + 13 + (sin8(ms / 12 + i * 77) + 256) * 4 / 512;
    line(cx + cos8(a) * in / 256, cy + sin8(a) * in / 256, cx + cos8(a) * out / 256, cy + sin8(a) * out / 256, 2, ORANGE);
  }
  disc(cx, cy, r, SUN);
}
void puff(int x, int y, int s, uint8_t c, int g) {   // s = size in percent, g = grow
  disc(x - 34 * s / 100, y + 4 * s / 100, 20 * s / 100 + g, c);
  disc(x - 6 * s / 100, y - 10 * s / 100, 29 * s / 100 + g, c);
  disc(x + 30 * s / 100, y + 2 * s / 100, 22 * s / 100 + g, c);
  rect(x - 34 * s / 100, y + 4 * s / 100 - g, 66 * s / 100, 20 * s / 100 + 2 * g + 1, c);
}
void cloud(int x, int y, int s, uint8_t c, uint8_t shade) {
  puff(x, y, s, BLACK, 3);           // a dark outline separates shapes without a background
  puff(x, y, s, shade, 0);
  puff(x - 2, y - 4 * s / 100, s * 92 / 100, c, 0);
}
void stars(uint32_t ms) {
  for (uint32_t i = 0; i < 30; i++) {
    uint32_t h = rnd(i + 11); int x = h % 236 + 2, y = (h >> 9) % 112 + 3, t = sin8(ms / 14 + (h >> 17));
    uint8_t c = t > 120 ? WHITE : t > -140 ? CLOUD2 : CLOUD3;
    px(x, y, c); px(x + 1, y, c); px(x, y + 1, c); px(x + 1, y + 1, c);
    if (i % 7 == 0 && t > 120) { px(x - 1, y, CLOUD3); px(x + 2, y, CLOUD3); px(x, y - 1, CLOUD3); px(x, y + 2, CLOUD3); }
  }
}
void moon(int cx, int cy, int r, int phase) {
  static const int8_t sea[][3] = {{-14,-12,11},{6,-18,8},{12,-4,9},{-18,8,8},{-4,16,6},{16,16,4},{-2,-2,5}};
  int k = cos8(phase * 256 / 1000);
  disc(cx, cy, r + 3, BLACK);
  for (int y = -r; y <= r; y++) {                    // row by row: testing each pixel is too slow for the clock
    int w = isqrt(r * r + r - y * y > 0 ? r * r + r - y * y : 0), t = w * k / 256;
    int from = phase < 500 ? t + 1 : -w, to = phase < 500 ? w : -t - 1;   // the lit part of this row
    if (from < -w) from = -w;
    if (to > w) to = w;
    span(cx - w, cx + w, cy + y, MOON3); span(cx + from, cx + to, cy + y, MOON1);
    for (auto& s : sea) {
      int sx = s[0] * r / 42, dy = y - s[1] * r / 42, sr = s[2] * r / 42, left = sr * sr - dy * dy;
      if (left < 0) continue;
      int sw = isqrt(left), a = sx - sw, b = sx + sw;
      span(cx + (a > from ? a : from), cx + (b < to ? b : to), cy + y, MOON2);
    }
    for (int d = 1; d < 4; d++) { int x = phase < 500 ? t + d : -t - d; if (x >= from && x <= to && ((x + y) & 1)) px(cx + x, cy + y, MOON3); }
  }
}
void rain(const State& s, int n, int top) {
  int slant = s.wind > 40 ? 8 : s.wind > 20 ? 5 : 2, h = kZoneH - top;
  for (int i = 0; i < n; i++) {
    uint32_t r = rnd(i + 301); int sp = 110 + (r >> 20) % 60, y = (int)(((r >> 8) % h + (uint32_t)(s.ms * sp / 1000)) % h);
    int x = (int)(r % 176) + 34 - y * slant / 10;
    line(x, top + y, x - slant, top + y + 10, 0, i % 4 ? BLUE : CLOUD1);
  }
}
void snow(const State& s, int n, int top) {
  int h = kZoneH - top + 6;
  for (int i = 0; i < n; i++) {
    uint32_t r = rnd(i + 701); int sp = 14 + (r >> 20) % 18, y = (int)(((r >> 8) % h + s.ms * sp / 1000) % h) - 3;
    int x = (int)((r % 240 + s.ms / 1000 * (s.wind / 6) + s.ms % 1000 * (s.wind / 6) / 1000) % 240) + sin8(s.ms / 18 + (r >> 13)) * 5 / 256;
    if (i % 3) disc(x, top + y, 1, WHITE); else disc(x, top + y, 2, i % 2 ? WHITE : CLOUD1);
  }
}
void fog(uint32_t ms) {
  static const uint8_t c[5] = {CLOUD3, CLOUD2, CLOUD1, CLOUD2, CLOUD3};
  for (int i = 0; i < 5; i++) {
    int w = 118 + (i * 37) % 50, x = 120 - w / 2 + sin8(ms / 45 + i * 70) * 26 / 256, y = 24 + i * 18;
    line(x, y, x + w, y, 4, c[i]);
  }
}
void bolt(uint32_t ms) {
  uint32_t cycle = ms / 4200, t = ms % 4200; int x = 92 + rnd(cycle) % 56;   // one strike per 4.2 s
  if (t > 420) return;
  uint8_t c = t < 260 ? SUN : ORANGE;
  line(x + 6, 76, x - 5, 94, 2, c); line(x - 5, 94, x + 6, 94, 2, c); line(x + 6, 94, x - 4, 115, 2, c);
}
void waiting(uint32_t ms) {   // by day, while there is no weather: a grey cloud and three dots taking turns
  cloud(120, 48, 80, CLOUD3, CLOUD3);
  for (int i = 0; i < 3; i++) disc(98 + i * 22, 96, 4, (ms / 400) % 3 == (uint32_t)i ? CLOUD1 : CLOUD3);
}
void fireworks(uint32_t ms) {
  static const uint8_t c[6] = {SUN, BLUE, RED, GREEN, PINK, WHITE};
  for (uint32_t b = 0; b < 4; b++) {
    uint32_t m = ms + b * 730, cyc = m / 2900, r = rnd(cyc * 7 + b + 40); int t = m % 2900;
    int cx = 36 + r % 168, cy = 28 + (r >> 9) % 34; uint8_t col = c[(r >> 17) % 6];
    if (t < 800) { int y = kZoneH - (kZoneH - cy) * t / 800; line(cx, y, cx, y + 7, 0, CLOUD2); continue; }
    t -= 800; if (t > 1700) continue;
    int reach = 56 * t / (t + 380), fall = t * t / 130000;
    for (int i = 0; i < 18; i++) {
      int a = i * 256 / 18 + (r >> 20), d = (i & 1) ? reach : reach * 6 / 10;
      int x = cx + cos8(a) * d / 256, y = cy + sin8(a) * d / 256 + fall;
      if (t > 1200 && ((i + t / 90) & 1)) continue;   // sparkle out
      disc(x, y, t < 900 ? 2 : 1, (i & 1) ? col : WHITE);
    }
  }
}
#include "holiday_scenes.h"
int glyph(const Font& f, uint16_t code) { for (int i = 0; i < f.count; i++) if (f.glyphs[i].code == code) return i; return 0; }
uint16_t next(const char*& p) { uint8_t c = *p++; if (c == 0xC2) return (uint8_t)*p++; return c; }
int width(const Font& f, const char* p) { int w = 0; while (*p) w += f.glyphs[glyph(f, next(p))].w; return w; }
// A packed font needs room for one glyph at "spare", in a part of the picture that is drawn later.
void text(const Font& f, const char* p, int y, uint8_t base, uint8_t* spare = nullptr) {
  int x = (kW - width(f, p)) / 2;
  while (*p) {
    const Glyph& g = f.glyphs[glyph(f, next(p))];
    if (f.packed && !unpack(f.data + g.off, f.packed - g.off, spare, (g.w * f.h + 3) >> 2)) { x += g.w; continue; }
    for (int j = 0; j < f.h; j++) for (int i = 0; i < g.w; i++) {
      int n = j * g.w + i, v = ((f.packed ? spare[n >> 2] : FLASH_BYTE(f.data + g.off + (n >> 2))) >> ((n & 3) * 2)) & 3;
      if (v) px(x + i, y + j, base + v - 1);
    }
    x += g.w;
  }
}
char* put(char* o, const char* s) { while (*s) *o++ = *s++; *o = 0; return o; }
char* num(char* o, int v) { if (v >= 10) *o++ = '0' + v / 10; *o++ = '0' + v % 10; *o = 0; return o; }
long days(int y, int m, int d) {                     // days since 1970-01-01
  y -= m <= 2; long era = y / 400; unsigned yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + (long)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
const char* words(uint8_t w) {
  if (w == 0) return "Clear"; if (w <= 2) return "Partly cloudy"; if (w == 3) return "Cloudy"; if (w <= 48) return "Fog";
  if (w <= 57) return "Drizzle"; if (w <= 67) return "Rain"; if (w <= 77) return "Snow"; if (w <= 82) return "Showers";
  if (w <= 86) return "Snow"; return "Storm";
}
uint16_t rgb(const State& s, int r, int g, int b) {
  bool party = activeHoliday(s) == HOLIDAY_FIREWORKS;   // New Year is never dimmed
  int level = party ? 255 : s.level;
  if (!party) { g = g * (1000 - s.warmth * 26 / 10) / 1000; b = b * (1000 - s.warmth * 62 / 10) / 1000; }
  r = r * level / 255; g = g * level / 255; b = b * level / 255;
  return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}
}  // namespace

int moonPhase(const State& s) {
  // New moon 2000-01-06 18:14 UTC; mean month 42,524 minutes. Good to about half a day.
  long m = (days(s.year, s.month, s.day) - 10962L) * 1440L + s.hour * 60 + s.minute - 1094;
  m %= 42524L; if (m < 0) m += 42524L;
  return (int)(m * 1000L / 42524L);
}
Holiday activeHoliday(const State& s) {
  if (s.holiday != HOLIDAY_AUTO) return s.holiday;
  if ((s.month == 12 && s.day == 31 && s.hour == 23 && s.minute >= 55) || (s.month == 1 && s.day == 1 && s.hour == 0 && s.minute < 30)) return HOLIDAY_FIREWORKS;
  Holiday today[4]; int count = 0; const int m = s.month, d = s.day; const long day = days(s.year, m, d);
  const auto add = [&](bool yes, Holiday h) { if (yes && count < 4) today[count++] = h; };
  add(s.birthday, HOLIDAY_CAKE);
  add((m == 12 && d >= 20) || (m == 1 && d <= 6), HOLIDAY_TREE);
  add(day - days(s.year, 1, 1) == 255, HOLIDAY_PROGRAMMER);            // day 256
  add(m == 3 && d == 14, HOLIDAY_PI); add(m == 5 && d == 4, HOLIDAY_SABERS); add(m == 10 && d == 31, HOLIDAY_PUMPKIN);
  add(m == 2 && d == 14, HOLIDAY_HEARTS); add(m == 4 && d == 12, HOLIDAY_ROCKET); add(m == 3 && d == 8, HOLIDAY_FLOWERS);
  add(m == 4 && d == 1, HOLIDAY_FOOLS); add(m == 8 && d == 12, HOLIDAY_METEORS); add(d == 13 && day % 7 == 1, HOLIDAY_CAT);      // 1970 began on a Thursday
  add(m == 4 && d == 22, HOLIDAY_GLOBE); add(s.easter && m == 12 && d == 6, HOLIDAY_BOOT);
  add(((s.easter & EASTER_WESTERN) && m == 12 && d == 25) || ((s.easter & EASTER_ORTHODOX) && m == 1 && d == 7), HOLIDAY_BELLS);
  add(m == 9 && d >= 16 && d <= 22 && day % 7 == 2, HOLIDAY_BEER);      // the Saturday after 15 September
  static const uint8_t moonYear[] = {48,37,26,44,34,23,42,31,50,39,28,46,35,24,43,32,22,41,30,48,37,26,45,33,23,42,32,50,39,28,46,35,24,43,33};      // Lunar New Year 2026..2060, day of the year
  add(s.year >= 2026 && s.year <= 2060 && day - days(s.year, 1, 1) + 1 == moonYear[s.year >= 2026 && s.year <= 2060 ? s.year - 2026 : 0], HOLIDAY_DRAGON);
  const long spring = day - days(s.year, 3, 31);
  add(((s.easter & EASTER_WESTERN) && spring == easterDay(s.year, false)) || ((s.easter & EASTER_ORTHODOX) && spring == easterDay(s.year, true)), HOLIDAY_EGGS);
  return count && s.ms % 80000 < 60000 ? today[s.ms / 80000 % count] : HOLIDAY_OFF;   // 60 s of the holiday, then 20 s of weather; two on one day take turns
}
bool timeUpsideDown(const State& s) {
  if (s.holiday == HOLIDAY_FOOLS) return s.ms % 6000 >= 3000;       // while the scene is tried out
  return s.holiday == HOLIDAY_AUTO && s.month == 4 && s.day == 1 && s.ms % 60000 >= 54000;
}
int easterDay(int y, bool orthodox) {
  if (orthodox) { const int a = y % 4, b = y % 7, c = y % 19, d = (19 * c + 15) % 30, e = (2 * a + 4 * b - d + 34) % 7; return d + e + 4; }      // 22 March by the old calendar is 4 April
  const int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, g = (8 * b + 13) / 25, h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4;
  const int l = (32 + 2 * e + 2 * i - h - k) % 7, m = (a + 11 * h + 22 * l) / 451; return h + l - 7 * m - 9;
}
void drawScene(const State& s, uint8_t* buf) {
  B = buf; under = false; clear();
  Holiday h = activeHoliday(s);
  static void (*const scenes[])(uint32_t) = {programmer, pi, sabers, pumpkin, hearts, rocket, flowers, eggs, cake, fools, meteors, cat, globe, boot, beer, dragon, bells};
  if (h == HOLIDAY_TREE) christmas(s.ms);
  else if (h == HOLIDAY_FIREWORKS) fireworks(s.ms);
  else if (h >= HOLIDAY_PROGRAMMER) scenes[h - HOLIDAY_PROGRAMMER](s.ms);
  else {
    uint8_t w = s.wmo; bool snowy = (w >= 71 && w <= 77) || w == 85 || w == 86, foggy = w == 45 || w == 48, storm = w >= 95 && w != kNoWeather;
    bool wet = (w >= 51 && w <= 67) || (w >= 80 && w <= 82) || storm;
    int drift = sin8(s.ms / 60) * 7 / 256;
    if (!s.isDay && w <= 2) stars(s.ms);
    if (w == kNoWeather) { if (!s.isDay) { stars(s.ms); moon(120, 60, 46, moonPhase(s)); } else waiting(s.ms); }
    else if (w == 0) { if (s.isDay) sun(120, 60, 32, s.ms); else moon(120, 60, 46, moonPhase(s)); }
    else if (foggy) fog(s.ms);
    else if (w <= 2) {
      if (s.isDay) sun(148, 44, 24, s.ms); else moon(146, 46, 36, moonPhase(s));
      cloud(102 + drift, 80, 92, CLOUD1, CLOUD2);
    } else {
      if (s.isDay) { if (w != 3 && !storm && w != 65 && w != 67) sun(160, 38, 16, s.ms); } else moon(162, 34, 26, moonPhase(s));
      bool heavy = storm || w == 65 || w == 67 || w == 82;
      if (wet) rain(s, w < 58 ? 14 : heavy ? 44 : 26, 66);
      if (snowy) snow(s, w == 75 || w == 86 ? 44 : 26, 66);
      if (w == 3) { cloud(150 - drift, 46, 78, CLOUD2, CLOUD3); cloud(104 + drift, 70, 104, CLOUD1, CLOUD2); }
      else cloud(114 + drift, 47, 104, heavy ? CLOUD2 : CLOUD1, heavy ? CLOUD3 : CLOUD2);
      if (storm) bolt(s.ms);
    }
  }
  if (s.event) { disc(225, 14, 10, BLACK); disc(225, 14, 7, RED); }
  under = false;
}
void drawClock(const State& s, uint8_t* buf) {
  static const char* const mon[] = {"January","February","March","April","May","June","July","August","September","October","November","December"};
  static const char* const wd[] = {"Thu","Fri","Sat","Sun","Mon","Tue","Wed"};
  B = buf; clear();
  char t[32], *o = t; int h = s.hour;
  if (s.h12) { h %= 12; if (!h) h = 12; } else if (h < 10) *o++ = '0';
  o = num(o, h); *o++ = ':'; if (s.minute < 10) *o++ = '0'; num(o, s.minute);
  uint8_t* const below = B + 82 * kW / 2;                 // the line under the time comes later
  text(kTimeFont, t, 1, 1, below); __builtin_memset(below, 0, kBufBytes - 82 * kW / 2);
  if (timeUpsideDown(s)) for (int i = 0, j = 82 * kW / 2 - 1; i < j; i++, j--) {      // from both ends, two pixels at a time
    const uint8_t a = B[i], b = B[j]; B[i] = (uint8_t)(b << 4 | b >> 4); B[j] = (uint8_t)(a << 4 | a >> 4);
  }
  o = t;
  if (s.wmo == kNoWeather || ((s.ms / 8000) & 1)) { o = put(o, wd[days(s.year, s.month, s.day) % 7]); *o++ = ' '; o = num(o, s.day); *o++ = ' '; put(o, mon[s.month - 1]); }
  else { int v = s.temp; if (v) *o++ = v > 0 ? '+' : '-'; o = num(o, v < 0 ? -v : v); o = put(o, "\xC2\xB0 "); put(o, words(s.wmo)); }
  text(kInfoFont, t, 86, 4);
}
void scenePalette(const State& s, uint16_t out[16]) {
  const Holiday h = activeHoliday(s); const int picture = pictureOf(h); const uint8_t* own = picture >= 0 ? kPictures[picture].colours : h == HOLIDAY_SABERS ? kSaberColours : h == HOLIDAY_GLOBE ? kGlobeColours : nullptr;
  for (int i = 0; i < 16; i++) {
    if (!own || !i) { out[i] = rgb(s, kPal[i][0], kPal[i][1], kPal[i][2]); continue; }
    out[i] = rgb(s, own[i * 3 - 3], own[i * 3 - 2], own[i * 3 - 1]);
  }
}
void clockPalette(const State& s, uint16_t out[16]) {
  bool cold = s.wmo != kNoWeather && s.temp <= 0; out[0] = 0;
  for (int i = 1; i <= 3; i++) {
    out[i] = rgb(s, 244 * i / 3, 247 * i / 3, 245 * i / 3);
    out[i + 3] = rgb(s, (cold ? 150 : 255) * i / 3, (cold ? 210 : 201) * i / 3, (cold ? 245 : 110) * i / 3);
  }
  for (int i = 7; i < 16; i++) out[i] = 0;
}
