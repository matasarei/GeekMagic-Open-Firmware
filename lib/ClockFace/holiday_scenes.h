// The scenes for special dates. Part of scene.cpp, which provides the shapes and the colours. 240 x 120 like the weather.
// Most are pictures that stand still, with a moving background drawn behind them.
#pragma once
#include "pictures.h"

const uint8_t kDigits[10][7] FLASH_DATA = {{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},
  {31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12}};
void digit(int x, int y, int scale, int d, uint8_t c) {
  for (int j = 0; j < 7; j++) { const int bits = FLASH_BYTE(&kDigits[d][j]); for (int i = 0; i < 5; i++) if (bits >> (4 - i) & 1) rect(x + i * scale, y + j * scale, scale, scale, c); }
}
void oval(int cx, int cy, int rx, int ry, uint8_t c) {
  for (int y = -ry; y <= ry; y++) { const int w = rx * isqrt((ry * ry - y * y) * 256 / (ry * ry) * 256 >> 4) >> 6; span(cx - w, cx + w, cy + y, c); }
}
int rise(uint32_t t, uint32_t from, uint32_t length) {               // 0..256, eased
  if (t <= from) return 0;
  if (t >= from + length) return 256;
  const int k = (t - from) * 256 / length; return k * k * (768 - 2 * k) >> 16;
}

int quarter(int a) { return a >= 256 ? 256 : (kSin[a >> 2] * (4 - (a & 3)) + kSin[(a >> 2) + 1] * (a & 3)) >> 2; }      // sine of 0..256, a quarter turn
int sin10(int a) { a &= 1023; const int q = a & 255, v = quarter(a & 256 ? 256 - q : q); return a & 512 ? -v : v; }      // 1024 steps per turn

// Unpacks deflate data into the picture buffer. False if it is damaged.
struct Unpacker {
  const uint8_t* in; int left; uint32_t bits = 0; int have = 0, out = 0; bool bad = false;
  struct Codes { uint16_t count[16]; uint16_t* symbols; };
  int take(int n) {
    while (have < n) { if (left-- <= 0) { bad = true; return 0; } bits |= (uint32_t)FLASH_BYTE(in) << have; in++; have += 8; }
    const int v = bits & ((1u << n) - 1); bits >>= n; have -= n; return v;
  }
  void build(Codes& c, const uint8_t* lengths, int n) {
    uint16_t at[16]; for (uint16_t& k : c.count) k = 0;
    for (int i = 0; i < n; i++) c.count[lengths[i]]++;
    c.count[0] = 0; at[1] = 0; for (int i = 1; i < 15; i++) at[i + 1] = at[i] + c.count[i];
    for (int i = 0; i < n; i++) if (lengths[i]) c.symbols[at[lengths[i]]++] = i;
  }
  int symbol(const Codes& c) {
    int code = 0, first = 0, index = 0;
    for (int length = 1; length < 16; length++) {
      code |= take(1); const int n = c.count[length]; if (code - n < first) return c.symbols[index + code - first];
      index += n; first = (first + n) << 1; code <<= 1; if (bad) break;
    }
    bad = true; return 256;
  }
  bool run() {
    static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    for (bool last = false; !last && !bad;) {
      last = take(1); if (take(2) != 2) return false;                 // the generator only makes this kind
      const int literals = take(5) + 257, distances = take(5) + 1, codes = take(4) + 4; if (literals > 286 || distances > 30) return false;
      uint8_t lengths[320] = {}; uint16_t symbols[288], far[30]; Codes a, b; a.symbols = symbols; b.symbols = far;
      for (int i = 0; i < codes; i++) lengths[order[i]] = take(3);
      build(a, lengths, 19); for (int i = 0; i < 19; i++) lengths[i] = 0;
      for (int i = 0; i < literals + distances && !bad;) {
        int s = symbol(a), again = 1; if (s >= 16) { again = s == 16 ? 3 + take(2) : s == 17 ? 3 + take(3) : 11 + take(7); s = s == 16 && i ? lengths[i - 1] : 0; }
        if (i + again > literals + distances) return false;
        while (again--) lengths[i++] = s;
      }
      if (bad) return false;
      build(b, lengths + literals, distances); build(a, lengths, literals);
      for (int s; (s = symbol(a)) != 256 && !bad;) {
        if (s < 256) { if (out >= kBufBytes) return false; B[out++] = s; continue; }
        s -= 257; if (s > 28) return false;
        const int more = s < 8 || s == 28 ? 0 : (s >> 2) - 1; int length = s == 28 ? 258 : s < 8 ? 3 + s : 3 + ((4 + (s & 3)) << more) + take(more);
        const int d = symbol(b); if (d > 29) return false;
        const int wide = d < 4 ? 0 : (d >> 1) - 1, back = d < 4 ? 1 + d : 1 + ((2 + (d & 1)) << wide) + take(wide); if (back > out || out + length > kBufBytes) return false;
        while (length--) { B[out] = B[out - back]; out++; }
      }
    }
    return !bad && out == kBufBytes;
  }
};
void still(int picture) { Unpacker u{kPictures[picture].data, kPictures[picture].size}; if (!u.run()) clear(); under = true; }      // drawScene() ends "under"

void confetti(uint32_t ms, int colours) {              // colours 15, 14, ...
  for (int i = 0; i < 44; i++) {
    const uint32_t r = rnd(i + 500); const int y = ((r >> 8) % 128 + ms * (18 + r % 18) / 1000) % 128 - 6, x = (r >> 16) % 236 + sin8(ms / 14 + r) * 4 / 256, turn = (ms / 180 + i) % 3; rect(x, y, turn ? 6 : 3, turn == 1 ? 3 : 6, 15 - i % colours);
  }
}
void flakes(uint32_t ms, uint8_t c) {
  for (int i = 0; i < 40; i++) { const uint32_t r = rnd(i + 701); const int y = (int)(((r >> 8) % 130 + ms * (12 + i % 3 * 6) / 1000) % 130) - 5, x = (int)(r % 236) + sin8(ms / 20 + (r >> 13)) * 6 / 256; disc(x, y, 1 + i % 3, c); }
}
void twinkle(int x, int y, int r, uint8_t c) {                      // a star with four points
  for (int d = -r; d <= r; d++) { const int k = r - (d < 0 ? -d : d), w = k * k / (r + 6 * (r - k)); span(x - w, x + w, y + d, c); }
}
const uint8_t kHeart[40][2] FLASH_DATA = {{108,108},{150,53},{172,28},{186,12},{197,2},{205,0},{212,0},{217,0},{221,0},{224,0},{226,0},{227,0},{228,0},{227,0},{227,0},{225,0},{223,0},{220,0},{217,0},{213,0},{209,0},{204,0},{198,0},{192,0},{185,0},{177,0},{169,0},{160,0},{150,0},{140,0},{128,0},{116,0},{102,0},{88,0},{72,0},{56,0},{39,0},{22,0},{8,0},{0,0}};      // outer and inner half width of each row
void heart(int cx, int cy, int r, uint8_t c) {
  const int h = r * 9 / 4;
  for (int y = 0; y < h; y++) {
    const int at = y * 39 * 256 / h, row = at >> 8, k = at & 255;       // between two rows of the table
    const auto wide = [&](int side) { return (FLASH_BYTE(&kHeart[row][side]) * (256 - k) + FLASH_BYTE(&kHeart[row + 1][side]) * k) * r / 51200; };
    const int w = wide(0), in = wide(1); if (w <= in) continue;
    if (in) { span(cx - w, cx - in, cy + y - r * 5 / 4, c); span(cx + in, cx + w, cy + y - r * 5 / 4, c); } else span(cx - w, cx + w, cy + y - r * 5 / 4, c);
  }
}

void columns(uint32_t ms, int n, uint8_t (*value)(uint32_t)) {      // digits fall behind the picture; every column has its own speed
  for (int column = 0; column < n; column++) {
    const uint32_t r = rnd(column + 77), step = ms * (20 + r % 20) / 1000 + 2600; const int move = step % 26;
    for (int row = -1; row < 5; row++) { const uint32_t cell = step / 26 - row; const int tail = (cell + (r >> 9)) % 6; if (tail < 5) digit(3 + column * 21, row * 26 + move, 3, value(cell * 31 + column), tail == 0 ? 13 : tail < 3 ? 15 : 14); }
  }
}
void programmer(uint32_t ms) { still(PICTURE_PROGRAMMER); columns(ms, 11, [](uint32_t n) { return (uint8_t)(rnd(n) & 1); }); }
void pi(uint32_t ms) { still(PICTURE_PI); columns(ms, 11, [](uint32_t n) { static const uint8_t digits[] = {3,1,4,1,5,9,2,6,5,3,5,8,9,7,9,3}; return digits[n * 15 & 15]; }); }
int isqrt16(int v) { int r = 0; for (int b = 1 << 8; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
// A straight bar with square ends, w pixels to each side of its middle
void bar(int x0, int y0, int x1, int y1, int w, uint8_t c) {
  const int dx = x1 - x0, dy = y1 - y0, square = dx * dx + dy * dy, length = isqrt16(square); if (!length) return;
  const int low = (y0 < y1 ? y0 : y1) - w, high = (y0 < y1 ? y1 : y0) + w;
  for (int y = low; y <= high; y++) {
    int from = 0, to = kW - 1; const int v = y - y0;                 // between the long sides and between the ends
    if (dy) { const int a = x0 + (v * dx - w * length) / dy, b = x0 + (v * dx + w * length) / dy; const int l = a < b ? a : b, r = a < b ? b : a; from = l > from ? l : from; to = r < to ? r : to; } else if (v < -w || v > w) continue;
    if (dx) { const int a = x0 - v * dy / dx, b = x0 + (square - v * dy) / dx; const int l = a < b ? a : b, r = a < b ? b : a; from = l > from ? l : from; to = r < to ? r : to; } else if (v * dy < 0 || v * dy > square) continue;
    span(from, to, y, c);
  }
}
const uint8_t kSaberColours[45] = {14,42,102, 31,99,224, 79,168,255, 216,241,255, 255,255,255, 92,11,22, 216,30,44, 255,90,85, 255,220,214, 244,248,251, 169,180,191, 102,113,125, 56,66,77, 255,201,60, 255,232,138};
void sabers(uint32_t ms) {                             // two swords of light meet, press and part
  for (uint32_t i = 0; i < 16; i++) { const uint32_t h = rnd(i + 11); if (sin8(ms / 14 + (h >> 17)) > -100) rect(h % 236 + 2, (h >> 9) % 112 + 3, 2, 2, i % 3 ? 11 : 5); }
  const uint32_t t = ms % 3600; const bool touch = t > 640 && t < 2720; const int apart = 256 - rise(t, 300, 350) + rise(t, 2700, 600), shake = touch ? sin8(ms / 3) * 3 / 256 : 0, angle = 125 - apart * 95 / 256 + shake;
  const int s = sin10(angle), c = sin10(angle + 256), hum = rnd(ms / 70) & 1;
  for (int side = 0; side < 2; side++) {
    const int d = side ? -1 : 1, x0 = side ? 176 : 64, y0 = 113; const uint8_t first = side ? 6 : 1; const auto x = [=](int far) { return x0 + d * far * s / 256; }; const auto y = [=](int far) { return y0 - far * c / 256; };
    static const uint8_t wide[4] = {8, 6, 4, 2};
    for (int k = 0; k < 4; k++) { const int w = wide[k] + (k == 0 ? hum : 0); const uint8_t colour = k == 3 ? 5 : first + k; disc(x(134), y(134), w, colour); bar(x(26), y(26), x(134), y(134), w, colour); }
    bar(x(-2), y(-2), x(30), y(30), 5, 11); bar(x(-2) - 1, y(-2), x(30) - 1, y(30), 2, 10); bar(x(24), y(24), x(31), y(31), 7, 12); bar(x(-3), y(-3), x(3), y(3), 6, 12);
    for (int k = 7; k < 20; k += 5) bar(x(k), y(k), x(k + 3), y(k + 3), 5, 13);
    disc(x(21), y(21), 1, side ? 3 : 8);
  }
  if (touch) {
    const int y = 113 - 56 * c / (s < 60 ? 60 : s), glow = sin8(ms / 2) * 3 / 256;
    for (int i = 0; i < 10; i++) { const uint32_t r = rnd(i + ms / 260 * 13), age = ms % 260 + 30; const int a = r & 255, d = age * (30 + (r >> 8) % 60) / 260; disc(120 + cos8(a) * d / 256, y + sin8(a) * d / 256, 1, i & 1 ? 14 : 15); }
    disc(120, y, 12 + glow, 14); twinkle(120, y, 25 + glow * 2, 15); disc(120, y, 9, 15); twinkle(120, y, 14, 5); disc(120, y, 5, 5);
  }
}
void bat(int x, int y, int size, uint32_t ms) {
  const int flap = sin8(ms / 2 + x) * size / 256;
  for (int d = 0; d <= size * 2; d++) {
    const int lift = flap * d / (size * 2), top = y - lift - (d < size ? d / 3 : (size * 2 - d) / 3), low = y - lift + size / 2 - d / 5 + (d % size > size / 2 ? size - d % size : d % size) / 2;
    for (int j = top; j <= low; j++) { px(x + d, j, 15); px(x - d, j, 15); }
  }
  const int r = size / 3 + 1; for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r) px(x + i, y + 1 + j, 15);
  for (int j = 0; j < 4; j++) for (int i = 0; i < 2; i++) { px(x - 3 + i, y - size / 3 - j, 15); px(x + 2 + i, y - size / 3 - j, 15); }
}
void night(uint32_t ms, uint8_t c) {                   // stars that come and go
  for (int i = 0; i < 26; i++) { const uint32_t r = rnd(i + 55); const int size = (sin8(ms / 12 + (r >> 20)) + 200) * (2 + i % 4) / 456; if (size > 0) twinkle(6 + i * 9, 5 + (r >> 8) % 110, size, c); }
}
void bats(uint32_t ms) {
  static const uint16_t from[3] = {0, 150, 260}; static const uint8_t height[3] = {24, 58, 90}, size[3] = {13, 10, 12};
  for (int i = 0; i < 3; i++) { const uint32_t way = ms * (40 + i * 6) / 1000 + from[i]; const int x = (int)(way % 300) - 30; bat(i == 1 ? 240 - x : x, height[i] + sin8(way * 2 + i * 70) * 9 / 256, size[i], ms + i * 70); }
}
void pumpkin(uint32_t ms) { still(PICTURE_PUMPKIN); bats(ms); night(ms, 14); }
void cat(uint32_t ms) {                                // blinks, every third time twice
  still(PICTURE_CAT); const uint32_t t = ms % 4600, again = ms / 4600 % 3 == 2 && t >= 330 ? t - 330 : t; const int shut = again < 60 || (again >= 180 && again < 240) ? 1 : again < 180 ? 2 : 0;
  under = false;
  for (int side = 0; shut && side < 2; side++) {
    const int x = 109 + side * 22; const uint8_t fur = B[(43 * kW + 118 + side * 4) >> 1] & 15;
    for (int y = -7; y <= (shut == 2 ? 7 : -1); y++) { const int w = isqrt(56 - y * y); span(x - w, x + w, 43 + y, fur); }
    if (shut == 2) for (int d = -6; d <= 6; d++) { const int y = 46 - d * d / 12; px(x + d, y, 15); px(x + d, y + 1, 15); }
  }
  under = true; bats(ms); night(ms, 14);
}
void hearts(uint32_t ms) {
  still(PICTURE_HEARTS);
  for (int i = 0; i < 22; i++) {
    const uint32_t r = rnd(i + 900), way = ms * (14 + r % 16) / 1000 + (r >> 8) % 150; const int x = 6 + i * 71 % 228 + sin8(way * 3 + r) * 5 / 256, y = 134 - (int)(way % 150), size = 6 + (r >> 5) % 6;
    disc(x - size / 2, y - size / 2, size / 5, 14); heart(x, y, size, 15);
  }
}
void rocket(uint32_t ms) {                             // the stars fly past, so the rocket seems to move
  still(PICTURE_ROCKET);
  for (int i = 0; i < 26; i++) { const uint32_t r = rnd(i + 55), way = ms * (30 + i % 4 * 18) / 1000 + (r >> 8) % 190; const int far = way % 190, x = i * 14 + 50 - far * 171 / 256, y = far * 190 / 256 - 10; twinkle(x, y, 2 + i % 4 * 3 / 2, i % 3 ? 15 : 14); }
}
void petals(uint32_t ms, int n, int colours) {
  for (int i = 0; i < n; i++) { const uint32_t r = rnd(i + 210), way = ms * (14 + r % 14) / 1000 + (r >> 8) % 140; const int y = (int)(way % 140) - 10, x = 4 + i * 67 % 232 + sin8(way * 4 + r) * 12 / 256, turn = sin8(way * 5) * 3 / 256; oval(x, y, 7, 3 + (turn < 0 ? -turn : turn), 15 - i % colours); }
}
void flowers(uint32_t ms) { still(PICTURE_FLOWERS); petals(ms, 24, 2); }
void eggs(uint32_t ms) { still(PICTURE_EGGS); petals(ms, 24, 3); }
void cake(uint32_t ms) { still(PICTURE_CAKE); confetti(ms, 5); }
void fools(uint32_t ms) { still(PICTURE_FOOLS); confetti(ms, 4); }
void boot(uint32_t ms) { still(PICTURE_BOOT); flakes(ms, 15); }
void christmas(uint32_t ms) { still(PICTURE_TREE); flakes(ms, 15); }
void beer(uint32_t ms) {                               // bubbles rise in the beer and behind the mug
  still(PICTURE_BEER); under = false;
  for (int i = 0; i < 15; i++) { const uint32_t r = rnd(i + 130), way = (r >> 8) % 60 + ms * (13 + r % 14) / 1000; const int y = 103 - (int)(way % 60); disc(91 + i * 19 % 48 + sin8(way * 9 + r) * 2 / 256, y, y < 62 || i % 3 == 0 ? 2 : 1, 14); }      // inside, growing on the way up
  under = true;
  for (int i = 0; i < 34; i++) { const uint32_t r = rnd(i + 330), way = (r >> 8) % 136 + ms * (14 + r % 16) / 1000; const int y = 126 - (int)(way % 136), x = 3 + i * 53 % 234 + sin8(way * 5 + r) * 4 / 256, size = 2 + i % 4; disc(x - size / 3, y - size / 3, size / 3, 14); disc(x, y, size, 15); }
}
void dragon(uint32_t ms) {                             // firecrackers all around
  still(PICTURE_DRAGON);
  for (int b = 0; b < 6; b++) {
    const uint32_t m = ms + b * 310, r = rnd(m / 1800 * 7 + b), age = m % 1800; if (age > 1100) continue;
    const int cx = (b & 1 ? 176 : 8) + (r >> 4) % 56, cy = 14 + (r >> 10) % 90, d = 4 + age * 26 / 1100; for (int i = 0; i < 12; i++) { const int a = i * 256 / 12 + r; disc(cx + cos8(a) * d / 256, cy + sin8(a) * d / 256, age < 700 ? 2 : 1, i & 1 ? 14 : b % 3 ? 15 : 13); }
  }
}
void meteors(uint32_t ms) {                            // all of them come from the same corner of the sky
  stars(ms);
  static const uint8_t c[4] = {WHITE, CLOUD1, CLOUD2, CLOUD3};
  for (uint32_t i = 0; i < 5; i++) {
    const uint32_t m = ms + i * 1370, length = 2300 + i * 410, r = rnd(m / length * 11 + i); const int t = m % length; if (t > 1000) continue;
    const bool big = r % 5 == 0; const int dx = -200 - (int)(r >> 8) % 60, dy = 80 + (r >> 14) % 70, x = 90 + (r >> 3) % 190, y = -14 + (int)(r >> 20) % 50;
    const int head = t < 700 ? t : 700, tail = t < 300 ? 0 : t - 300;
    for (int k = 3; k >= 0; k--) {                                  // bright at the head, fading behind
      const int from = head - (head - tail) * k / 4, to = head - (head - tail) * (k + 1) / 4; if (from <= to) continue;
      line(x + dx * from / 900, y + dy * from / 900, x + dx * to / 900, y + dy * to / 900, k == 0 ? (big ? 2 : 1) : k < (big ? 3 : 2) ? 1 : 0, c[k]);
    }
    if (t < 700) disc(x + dx * head / 900, y + dy * head / 900, big ? 3 : 2, big ? SUN : WHITE);
  }
}
void rock(int x, int y) {                              // the Moon: dark grey and round, craters with a bright edge, a little gloss
  static const int8_t craters[4][3] = {{-4,2,2}, {3,-3,2}, {3,5,2}, {-1,-7,1}};
  disc(x, y, 12, MOON2); disc(x - 1, y - 1, 10, MOON3); disc(x - 2, y - 2, 7, MOON1);
  for (const auto& c : craters) { disc(x + c[0] + 1, y + c[1] + 1, c[2], MOON1); disc(x + c[0], y + c[1], c[2], MOON2); }
  for (int d = 0; d < 4; d++) rect(x - 8 + d, y - 4 - d, 2, 2, 2);
}
// The Moon keeps 8..10 and the stars use 1, 3 and 4 like the weather. Sea and land have five shades each, from light to dark.
const uint8_t kGlobeColours[45] = {246,250,252, 176,212,238, 196,238,255, 20,98,184, 92,194,252, 66,170,246, 40,138,226, 164,163,162, 88,87,90, 128,127,128, 112,218,100, 212,250,176, 80,200,88, 48,170,78, 28,134,66};
void globe(uint32_t ms) {                              // the Earth turns and the Moon goes around it
  static const uint8_t sea[5] = {3, 5, 6, 7, 4}, ground[5] = {12, 11, 13, 14, 15};
  stars(ms);
  const int r = 55, cx = 120, cy = 60, spin = (int)(ms / 14), around = (int)(ms / 48), mx = cx + cos8(around) * 94 / 256, my = cy + sin8(around) * 16 / 256; const bool behind = (around & 255) >= 128;
  if (behind) rock(mx, my);
  disc(cx, cy, r + 3, BLACK); int lat = 0;
  for (int y = 0; y <= r; y++) {                       // the northern and the southern row together
    while (quarter(lat) * r < y * 256) lat++;
    const int w = isqrt(r * r + r - y * y); int lon = 0; bool before[4];
    for (int x = 0; x <= w; x++) {
      while (lon < 256 && quarter(lon) * w < x * 256) lon++;
      for (int k = 0; k < 4; k++) {
        const int down = k & 2 ? 256 + lat : 255 - lat, east = (k & 1 ? lon : -lon) + spin, px0 = k & 1 ? x : -x, py0 = k & 2 ? y : -y; const bool land = earthLand(east & 1023, down > 511 ? 511 : down);
        const int a = px0 + 17, b = py0 + 20, far = a * a + b * b, g = px0 + py0 + 55, q = px0 - py0 - 6;                 // the light comes from the upper left
        int shade = far < 35 * 35 ? 1 : far < 53 * 53 ? 2 : far < 67 * 67 ? 3 : 4;
        if (g * g * 4 + q * q < 18 * 18) shade = 0;                                                                       // the gloss
        if (x && land != before[k] && !land && shade > 1) shade--;                                                            // shallow water at the coast
        before[k] = land; const bool ice = land ? lat > 184 : lat > 226;
        px(cx + px0, cy + py0, ice ? (shade > 2 ? 2 : 1) : land ? ground[shade] : sea[shade]);
      }
    }
  }
  if (!behind) { disc(mx, my, 14, BLACK); rock(mx, my); }
}

int pictureOf(Holiday h) {                             // -1: drawn with the colours of the weather
  switch (h) {
    case HOLIDAY_TREE: return PICTURE_TREE; case HOLIDAY_PROGRAMMER: return PICTURE_PROGRAMMER; case HOLIDAY_PI: return PICTURE_PI; case HOLIDAY_PUMPKIN: return PICTURE_PUMPKIN; case HOLIDAY_HEARTS: return PICTURE_HEARTS;
    case HOLIDAY_ROCKET: return PICTURE_ROCKET; case HOLIDAY_FLOWERS: return PICTURE_FLOWERS; case HOLIDAY_EGGS: return PICTURE_EGGS; case HOLIDAY_CAKE: return PICTURE_CAKE; case HOLIDAY_FOOLS: return PICTURE_FOOLS;
    case HOLIDAY_CAT: return PICTURE_CAT; case HOLIDAY_BOOT: return PICTURE_BOOT; case HOLIDAY_BEER: return PICTURE_BEER; case HOLIDAY_DRAGON: return PICTURE_DRAGON; default: return -1;
  }
}
