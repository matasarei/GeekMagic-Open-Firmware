#include "lava.h"

namespace {
const int kEdge = 1990, kSoft = 170;                   // 4096 = 1: where the wax begins, and how wide its smooth edge is
int limit(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
uint16_t rgb(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
int root(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }

void push(Lava& l, float s) {                          // heat, buoyancy, and blobs that make room for each other
  int high = 0, low = 0; float middle = 0; for (const Lava::Blob& b : l.blobs) { high += b.y < 88; low += b.y > 165; middle += b.y / kBlobs; }
  for (Lava::Blob& b : l.blobs) {
    // Every blob has its own pace, and where it gets crowded the next one turns around sooner: the wax stays spread out
    const float change = b.y > 165 ? (b.y > 204 || low > 2 ? 0.30f + (low > 2 ? (low - 2) * 0.35f : 0) : 0.015f) : b.y < 88 ? (b.y < 64 || high > 2 ? -0.30f - (high > 2 ? (high - 2) * 0.35f : 0) : -0.015f) : 0;
    b.heat += change * s * b.pace; b.heat = b.heat < 0 ? 0 : b.heat > 1 ? 1 : b.heat;
    float lift = (128 - middle) * 0.5f, side = (120 - b.x) * (b.y > 120 ? 0.22f : -0.10f);      // up in the middle, down at the sides
    for (const Lava::Blob& c : l.blobs) { const float dx = b.x - c.x, dy = b.y - c.y, q = dx * dx + dy * dy + 60, m = b.r + c.r; if (&b != &c && q < m * m * 1.4f) { side += dx * 1500 / q; lift += dy * 1300 / q; } }
    b.vx += (side - b.vx * 1.6f) * s; b.vy += ((0.5f - b.heat) * 52 + lift - b.vy * 1.5f) * s; b.x += b.vx * s; b.y += b.vy * s;
    const float wall = b.r + 5; if (b.x < wall) { b.x = wall; b.vx *= 0.5f; } if (b.x > kLavaW - wall) { b.x = kLavaW - wall; b.vx *= 0.5f; }
    if (b.y < b.r) { b.y = b.r; b.vy *= 0.5f; } if (b.y > 222) { b.y = 222; b.vy *= 0.5f; }
  }
}
uint16_t fade(uint16_t c, int part) {                  // 0..32
  const uint32_t w = (c | (uint32_t)c << 16) & 0x07E0F81F, v = (w * part >> 5) & 0x07E0F81F; return (uint16_t)(v | v >> 16);
}
uint32_t rnd(Lava& l, uint32_t n) { uint32_t v = l.noise; v ^= v << 13; v ^= v >> 17; v ^= v << 5; l.noise = v; return (v >> 4) % n; }
void renew(Lava& l, int i, int y) { l.bubbles[i] = {(int)(20 + (i * 83 + rnd(l, 40)) % 200) * 256, y * 256, (uint16_t)(12 + rnd(l, 15)), (uint16_t)rnd(l, 65536), (uint8_t)(11 + (i * 3 + rnd(l, 2)) % 6)}; }
int swayed(const Lava::Bubble& b) { const int t = (b.sway >> 7) - 256, h = t < 0 ? t + 256 : 256 - t; return b.x + (h * h * (768 - 2 * h) >> 14) - 512; }      // up to 2 pixels to each side
void rise(Lava& l, int ms) {
  for (int i = 0; i < kBubbles; i++) { Lava::Bubble& b = l.bubbles[i]; b.y -= b.speed * ms * 256 / 1000; b.sway = (uint16_t)(b.sway + ms * 26); if (b.y < -b.r * 256) renew(l, i, kLavaW + 18); }
}
void bubble(Lava& l, const Lava::Bubble& b, int y, uint16_t* out) {      // one line of a small ball, only where there is no wax
  const int dy = y * 256 + 128 - b.y, r = b.r * 256; if (dy >= r || dy <= -r) return;
  const int cx = swayed(b), k = 65536 / b.r, ny = (dy >> 4) * k >> 12;
  for (int x = limit((cx - r) >> 8, 0, kLavaW), end = limit(((cx + r) >> 8) + 1, 0, kLavaW); x < end; x++) {
    if (l.solid[x]) continue;                         // a soft edge is painted over, or a dark line would stay
    const int nx = ((x * 256 + 128 - cx) >> 4) * k >> 12, flat = (nx * nx + ny * ny) >> 8; if (flat >= 256) continue;
    const uint16_t tone = l.tones[(y & 1) * 2 + (x & 1)][limit((l.height[flat] * 204 - nx * 92 - ny * 122) >> 9, 0, 127)]; const int part = (256 - flat) * b.r >> 4;
    out[x] = part >= 32 ? tone : fade(tone, part); l.solid[x] = part >= 32;
  }
}
// Adds one blob: x and y in 1/16 pixels, it reaches as far as "wide" and "tall" pixels
void melt(Lava& l, int x, int y, int wide, int tall, int strength) {
  const int far = wide * wide * 16, k = (1 << 24) / far, stretch = wide * 256 / tall;
  const int left = limit((x >> 4) - wide, 0, 239) >> 2, right = limit((((x >> 4) + wide) >> 2) + 1, 0, kLavaGrid - 1), top = limit((y >> 4) - tall, 0, 239) >> 2, bottom = limit((((y >> 4) + tall) >> 2) + 1, 0, kLavaGrid - 1);
  for (int j = top; j <= bottom; j++) {
    const int dy = ((j * 64 - 32 - y) * stretch) >> 8, up = dy * dy >> 4; int16_t* f = l.field[j];
    for (int i = left; i <= right; i++) { const int dx = i * 64 - 32 - x, d = (dx * dx >> 4) + up; if (d >= far) continue; const int q = 4096 - (d * k >> 12); if (q > 0) f[i] = (int16_t)(f[i] + ((q * q >> 12) * strength >> 8)); }
  }
}
void colours(Lava& l, int y) {                         // from yellow at the bottom to pink at the top; each from dark to glossy
  const int k = y < 120 ? y : y - 120, r = y < 120 ? 236 + k * 19 / 120 : 255, g = y < 120 ? 34 + k * 44 / 120 : 78 + k * 100 / 120, b = y < 120 ? 150 - k * 96 / 120 : 54 - k * 30 / 120;
  const int dim = l.level + (l.level >> 7);            // 0..256, so nothing has to be divided
  for (int i = 0; i < 128; i++) {
    const int light = i * 2, m = limit(92 + (light * 180 >> 8), 78, 272), gloss = limit((light - 232) * 11, 0, 220), more = m > 220 ? m - 220 : 0;
    int R = limit(r * m >> 8, 0, 255), G = limit((g * m >> 8) + more, 0, 255), B = limit((b * m >> 8) + more / 2, 0, 255);
    R += (255 - R) * gloss >> 8; G += (255 - G) * gloss >> 8; B += (255 - B) * gloss >> 8;
    R = limit(R * dim >> 8, 0, 249); G = limit(G * dim >> 8, 0, 252); B = limit(B * dim >> 8, 0, 249);
    for (int k = 0; k < 4; k++) { static const uint8_t add[4] = {0, 4, 6, 2}; const int a = add[k]; l.tones[k][i] = l.level ? rgb(R + a, G + (a >> 1), B + a) : 0; }
  }
}
}  // namespace

void lavaReset(Lava& l, uint32_t seed) {
  uint32_t n = seed | 1; l.level = 255; l.noise = n;
  for (int i = 0; i < kBubbles; i++) renew(l, i, 20 + i * 48);
  for (int i = 0; i < kBlobs; i++) {
    n ^= n << 13; n ^= n >> 17; n ^= n << 5;
    l.blobs[i] = {60.0f + (n & 127), 35.0f + i * 29, 0, 0, i & 1 ? 0.1f : 0.9f, 20 + (i * 3 % 7) * 1.9f, 0.7f + (n >> 8 & 255) / 300.0f};
  }
  for (int i = 0; i < 257; i++) l.height[i] = (uint8_t)limit(root((256 - i) * 256), 0, 255);
  for (int i = 0; i < 194; i++) l.root[i] = (uint16_t)root(i * 64 * 4096);
}

void lavaStep(Lava& l, uint32_t elapsedMs) {
  l.band = 0; rise(l, elapsedMs > 100 ? 100 : (int)elapsedMs);
  push(l, (elapsedMs > 100 ? 100 : elapsedMs) / 1000.0f);
  __builtin_memset(l.field, 0, sizeof(l.field));
  melt(l, 120 * 16, 262 * 16, 128, 44, 280);           // the warm pool at the bottom
  for (const Lava::Blob& b : l.blobs) { const int reach = (int)(b.r * 1.42f + 0.5f); melt(l, (int)(b.x * 16), (int)(b.y * 16), reach, reach, 256); }
  for (auto& line : l.field) for (int16_t& f : line) if (f) { const int v = limit(f, 0, 12287), i = v >> 6; f = (int16_t)(l.root[i] + ((l.root[i + 1] - l.root[i]) * (v & 63) >> 6)); }
}

void lavaLine(Lava& l, int y, uint16_t* out) {
  const int j = (y + 2) >> 2, down = (y + 2) & 3, rest = 4 - down, last = kLavaGrid - 1;
  const int16_t *a = l.field[j ? j - 1 : 0], *b = l.field[j], *c = l.field[j < last ? j + 1 : last], *d = l.field[j < last - 1 ? j + 2 : last];
  for (int i = 0; i <= last; i++) {
    const int w = i ? i - 1 : 0, e = i < last ? i + 1 : last;
    l.row[i] = {b[i] * rest + c[i] * down, (b[e] - b[w]) * rest + (c[e] - c[w]) * down, (c[i] - a[i]) * rest + (d[i] - b[i]) * down};
  }
  if ((y >> 2) + 1 != l.band) { l.band = (uint8_t)((y >> 2) + 1); colours(l, y); }      // new colours every four lines
  __builtin_memset(l.solid, 0, sizeof(l.solid));
  for (int i = 0; i < last; i++) {
    const int x = i * 4 - 2; const Lava::Node &p = l.row[i], &q = l.row[i + 1];
    if (p.v < kEdge * 4 && q.v < kEdge * 4) { for (int f = i ? 0 : 2; f < 4 && x + f < kLavaW; f++) out[x + f] = 0; continue; }
    int hx = p.x * 36, hy = p.y * 36, hv = p.v * 4; const int sx = (q.x - p.x) * 9, sy = (q.y - p.y) * 9, sv = q.v - p.v;
    for (int f = 0; f < 4; f++, hx += sx, hy += sy, hv += sv) {
      if ((unsigned)(x + f) >= (unsigned)kLavaW) continue;
      const int v = hv >> 4; if (v <= kEdge) { out[x + f] = 0; continue; }
      const int nx = -(hx >> 10), ny = -(hy >> 10), flat = (nx * nx + ny * ny) >> 8;      // which way the surface looks, 256 = 1
      const int light = (l.height[flat > 256 ? 256 : flat] * 204 - nx * 92 - ny * 122) >> 9; const uint16_t tone = l.tones[(y & 1) * 2 + ((x + f) & 1)][limit(light, 0, 127)];
      l.solid[x + f] = v >= kEdge + kSoft; out[x + f] = v >= kEdge + kSoft ? tone : fade(tone, (v - kEdge) * 49 >> 8);
    }
  }
  for (const Lava::Bubble& b : l.bubbles) bubble(l, b, y, out);
}
