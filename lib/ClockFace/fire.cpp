#include "fire.h"
#include "feed.h"

namespace {
const int kBase = 78, kTall = 74;                     // grid row where the flame stands, and its greatest height

uint32_t rnd(Fire& f, uint32_t n) { uint32_t v = f.noise; v ^= v << 13; v ^= v >> 17; v ^= v << 5; f.noise = v; return v % n; }
int clamp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
// The chip has no divide instruction, so everything done per pixel multiplies and shifts instead
uint16_t rgb(int r, int g, int b, int level) { level++; return (uint16_t)((clamp(r) * level >> 8) >> 3 << 11 | (clamp(g) * level >> 8) >> 2 << 5 | (clamp(b) * level >> 8) >> 3); }
int ease(int t) { return t * t * (768 - 2 * t) >> 16; }
// Smooth noise 0..255; x and y in 1/256 cells, repeats every 32 cells
int smooth(const Fire& f, uint32_t x, uint32_t y) {
  int ix = x >> 8 & 31, iy = y >> 8 & 31, fx = ease(x & 255), fy = ease(y & 255), jx = (ix + 1) & 31;
  const uint8_t *a = f.lattice + iy * 32, *b = f.lattice + ((iy + 1) & 31) * 32;
  int top = a[ix] * (256 - fx) + a[jx] * fx, low = b[ix] * (256 - fx) + b[jx] * fx;
  return (top * (256 - fy) + low * fy) >> 16;
}
uint32_t scroll(const Fire& f, uint32_t perSecond) { return f.ms * perSecond >> 10; }   // wraps without a jump

void drawFlame(Fire& f) {
  const int n = kFireGrid;
  int flick = smooth(f, scroll(f, 700), 900), grown = f.age < 2500 ? 70 + (int)f.age * 186 / 2500 : 256;
  int tall = (kTall * (200 + flick * 80 / 255) >> 8) * grown >> 8;
  for (int y = 0; y < n; y++) {
    uint8_t* row = f.heat + y * n; int h = kBase - y;
    if (h > tall || h < 0) { for (int x = 0; x < n; x++) row[x] = 0; continue; }
    int u = h * 256 / (tall ? tall : 1);              // 0 at the foot, 256 at the tip
    int wide = (38 * 256 + u * 10 - (u * u >> 8) * 44 - (h < 14 ? (14 - h) * (14 - h) * 27 : 0));                      // 1/256 cells: a drop, widest low down
    if (wide < 500) wide = 500;
    int bend = ((smooth(f, 300 + h * 14, scroll(f, 420) ) - 128) * u >> 8) * 34 + ((smooth(f, 2100 + h * 34, scroll(f, 1300)) - 128) * u >> 8) * 14;
    int inverse = 65536 * 4 / wide, foot = h < 14 ? 14 - h : 0, cut = 105 + (u * 170 >> 8) - foot * 4, body = 340 - (u * 78 >> 8) - foot * foot * 5 / 4;
    uint32_t up1 = y * 24 + scroll(f, 1500), up2 = y * 50 + scroll(f, 2700);
    for (int x = 0; x < n; x++) {
      int off = (x - n / 2) * 256 + 128 - bend, d = off * inverse >> 10; if (d < 0) d = -d;   // 256 at the edge of the drop
      if (d > 330) { row[x] = 0; continue; }
      int noise = (smooth(f, x * 36 + 1000, up1) * 5 + smooth(f, x * 80, up2) * 3) >> 3;
      row[x] = clamp(body - (d * d * (d > 200 ? 200 + d / 2 : 300) >> 16) - (noise * cut >> 7));
    }
  }
  for (int x = 0; x < n; x++) f.heat[n * n + x] = 0;
}
void light(Fire& f, Spark& s) {
  s.x = (60 + rnd(f, 120)) * 256; s.y = (120 + rnd(f, 80)) * 256; s.vx = (int)rnd(f, 13) - 6; s.vy = -(12 + (int)rnd(f, 14)); s.life = 700 + rnd(f, 1300);
}
}  // namespace

void fireReset(Fire& f, uint32_t seed) {
  f.noise = seed | 1; f.ms = rnd(f, 1u << 20); f.age = 0;
  for (uint8_t& c : f.lattice) c = rnd(f, 256);
  for (Spark& s : f.sparks) { light(f, s); s.life = -(int)rnd(f, 3000); }
  drawFlame(f);
}
void fireStep(Fire& f, uint32_t ms) {
  if (ms > 100) ms = 100;                              // after a pause go on calmly
  f.ms += ms; f.age += f.age < 60000 ? ms : 0;
  for (Spark& s : f.sparks) {
    bool waiting = s.life <= 0; s.life += waiting ? (int)ms : -(int)ms;
    if (waiting) { if (s.life > 0) light(f, s); continue; }
    if (s.life <= 0) { s.life = -(int)(200 + rnd(f, 2600)); continue; }
    s.vx += (int)rnd(f, 5) - 2; s.x += s.vx * (int)ms; s.y += s.vy * (int)ms;
  }
  drawFlame(f);
}
void fireColours(Fire& f, uint8_t level) {             // black, dark red, orange, yellow, pale yellow
  f.level = level;
  for (int i = 0; i < 256; i++) {
    int h = i < 8 ? 0 : i - 8;
    f.colours[i] = rgb(h * 4, h < 40 ? h / 2 : 20 + (h - 40) * 6 / 5, h < 150 ? h / 12 : 12 + (h - 150) * 3 / 2, level);
  }
}
void fireLine(const Fire& f, int y, uint16_t* out) {
  const int n = kFireGrid; const uint8_t *a = f.heat + y / kFireScale * n, *b = a + n; int down = y % kFireScale;
  int left = a[0] * (3 - down) + b[0] * down; uint8_t hot[kFireW], *p = hot;
  for (int x = 0; x < n; x++) {
    int k = x < n - 1 ? x + 1 : x, right = a[k] * (3 - down) + b[k] * down;
    *p++ = left * 171 >> 9; *p++ = (left * 2 + right) * 57 >> 9; *p++ = (left + right * 2) * 57 >> 9;
    left = right; if (x % 8 == 0) feedScreen();
  }
  for (int x = 0; x < kFireW; x++) { out[x] = f.colours[hot[x]]; if (x % 16 == 0) feedScreen(); }
  for (const Spark& s : f.sparks) {
    int sx = s.x >> 8, sy = s.y >> 8; if (s.life <= 0 || y < sy || y > sy + 1 || sx < 0 || sx > kFireW - 2 || hot[sx] > 90) continue;
    int hot = s.life > 600 ? 255 : 60 + s.life * 195 / 600; out[sx] = out[sx + 1] = rgb(hot, hot * 5 / 9, hot / 8, f.level);
  }
}
