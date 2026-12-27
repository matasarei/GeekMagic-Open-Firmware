#include "galaxy.h"
#include <math.h>

namespace {
const int kTurnMs = 40000, kSpots = 46, kNone = 255, kEdge = 446;      // edge of the disc in the units of place(): 2.83 per pixel
const float kLight = 2.3f;

uint32_t mix(uint32_t n) { n = (n ^ 61) ^ (n >> 16); n *= 9; n ^= n >> 4; n *= 0x27d4eb2d; return n ^ (n >> 15); }
int limit(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
// The library's logarithm, power and sine would cost 10 KB of program space.
float natural(float x) { float s = 0; while (x < 0.7f) { x *= 2; s -= 0.6931472f; } const float y = (x - 1) / (x + 1), q = y * y; return s + 2 * y * (1 + q * (0.3333333f + q * 0.2f)); }
float power(float x) { if (x < -40) return 0; x = 1 + x / 1024; for (int i = 0; i < 10; i++) x *= x; return x; }      // e to the power of x
int sine(int a) {                                      // 65536 to a turn, -4096..4096
  a &= 65535; const bool minus = a >= 32768; a &= 32767; if (a > 16384) a = 32768 - a;
  const int x = a >> 2, q = x * x >> 12, v = x * (6434 - (q * (2646 - (q * 326 >> 12)) >> 12)) >> 12;
  return minus ? -v : v;
}
int noise(uint32_t seed, int a, int b, int wrap) {      // a and b in 1/256 cells, 0..255; b goes round
  const int i = a >> 8, j = (b >> 8) & (wrap - 1), k = (j + 1) & (wrap - 1); int f = a & 255, g = b & 255;
  f = f * f * (768 - 2 * f) >> 16; g = g * g * (768 - 2 * g) >> 16;
  auto cell = [&](int m, int n) { return (int)(mix(seed + m * 7919 + n * 31) >> 7 & 255); };
  const int p = cell(i, j) * (256 - f) + cell(i + 1, j) * f, q = cell(i, k) * (256 - f) + cell(i + 1, k) * f;
  return (p * (256 - g) + q * g) >> 16;
}
int spot(const Galaxy& g, int i, int& angle) {      // the glowing spots in the arms; gives the distance
  const uint32_t h = mix(i + 77); const int r = kEdge / 5 + (int)(h & 255) * (kEdge * 3 / 4) / 256;
  angle = (int)(g.turn - g.wind[r >> 1] + (i & 1) * 32768 + ((int)(h >> 8 & 255) - 128) * 14); return r;
}
}  // namespace

void galaxyReset(Galaxy& g, uint32_t seed) {
  g.seed = seed; g.turn = mix(seed) & 65535; g.orbit = 0; g.level = 0;
  for (int i = 0; i <= 256; i++) {
    const float t = i / 256.f, q = t * t;
    g.bend[i] = (uint8_t)lroundf(t * (0.9998660f + q * (-0.3302995f + q * (0.1801410f + q * (-0.0851330f + q * 0.0208351f)))) * 651.8986f - i * 2);
    g.longer[i] = (uint8_t)limit(lroundf((sqrtf(1 + q) - 1) * 512), 0, 255);
  }
  for (int i = 0; i < kGalaxyReach; i++) g.inverse[i] = (uint16_t)(65535 / (2 * i + 1));
  for (int i = 0, z = 0; i <= kGalaxyReach; i++) {
    const float r = (i < 2 ? 2 : i) / (float)kGalaxyReach; g.wind[i] = (uint16_t)(int)(natural(r) * 2.8f * 10430.378f);
    while (z < (kGalaxyZones - 1) * 8 && power(natural((z + 1) / ((kGalaxyZones - 1) * 8.f)) * 1.6f) <= (float)i / kGalaxyReach) z++;      // narrow zones in the middle
    g.zone[i] = z;
  }
  uint8_t arm[kGalaxyParts], lane[kGalaxyParts];
  for (int i = 0; i < kGalaxyParts; i++) {
    arm[i] = (uint8_t)(250 * power((sine(i * 512 + 16384) / 4096.f - 1) * 2.7f)); lane[i] = (uint8_t)(160 * power((sine(i * 512 + 16384 - 9900) / 4096.f - 1) * 9));
  }
  for (int q = 0; q < kGalaxyRings; q++) {
    const float r = (float)q / (kGalaxyRings - 1), edge = (1 - r) * 4 > 1 ? 1 : (1 - r) * 4, in = r * 7 > 1 ? 1 : r * 7;
    const int fall = (int)(256 * power(-1.9f * r) * edge * in), away = q * 256;
    for (int s = 0; s < kGalaxyParts; s++) {
      const int at = (s + (noise(seed, away / 12, s * 16, 8) - 128) * 30 / 256) & (kGalaxyParts - 1), slant = s * 256 + away / 2;
      const int soft = (noise(seed + 1, away / 6, slant / 4, 32) * 5 + noise(seed + 2, away / 3, slant / 2, 64) * 3) >> 3, cloud = limit((soft - 128) * 2 + 118, 0, 255);
      int d = arm[at] * (50 + (cloud * cloud * 6 >> 8)) / 150 + 22;      // 256 is 1.0
      d = (d * (256 - lane[at]) >> 8) * fall >> 8;
      g.dust[q][s] = (uint8_t)(255 * d / (d + 200));                        // fine steps where it is dark
    }
  }
  galaxyStep(g, 0);
}

void galaxyStep(Galaxy& g, uint32_t ms) {
  if (ms > 200) ms = 200;
  g.turn += ms * 65536 / kTurnMs; g.orbit += ms;
  for (uint8_t& f : g.first) f = kNone;
  for (int i = 0; i < kGalaxyStars; i++) {
    int r, angle;
    if (i < kSpots) r = spot(g, i, angle);
    else { const uint32_t h = mix(i * 3 + 1), q = mix(h + i); r = 50 + (h & 1023) * (kEdge - 50) / 1024; angle = (int)((q & 65535) + (uint32_t)((uint64_t)g.orbit * (65536 * 55 / 100) / kTurnMs * kEdge / (r < 80 ? 80 : r))); }
    const int u = r * sine(angle + 16384) >> 12, v = (r * sine(angle) >> 12) * 133 >> 8, x = 120 + ((u - v) >> 2), y = 120 - ((u + v) >> 2);
    if ((unsigned)x >= 239 || (unsigned)y >= 239) continue;
    g.x[i] = x; g.next[i] = g.first[y]; g.first[y] = i;
  }
}

void galaxyColours(Galaxy& g, uint8_t level) {
  if (g.level == level && level) return;
  g.level = level;
  for (int z = 0; z < kGalaxyZones; z++) {
    const float r = z ? power(natural(z / (float)(kGalaxyZones - 1)) * 1.6f) : 0, k = r * 1.7f > 1 ? 1 : r * 1.7f, away = r * 158 * 0.85f, core = 1.5f * power(-away / 9) + 0.55f * power(-away / 22);
    const float dust[3] = {1.05f - 0.63f * k, 0.80f - 0.14f * k, 0.55f + 0.70f * k}, middle[3] = {1, 0.8f, 0.48f};
    for (int i = 0; i < kGalaxyLights; i++) {
      const float d = 200.f / 256 * i / (32.5f - i); int c[3];
      for (int n = 0; n < 3; n++) { const float v = (0.965f - power(-kLight * (d * dust[n] + core * middle[n]))) * 1.12f; c[n] = v <= 0 ? 0 : (int)((v > 1 ? 1 : v) * level * 16); }
      for (int m = 0; m < 2; m++) {
        const int five = m ? 96 : 32, six = five / 2;
        g.tones[m][z][i] = (uint16_t)(limit(c[0] + five, 0, 4095) >> 7 << 11 | limit(c[1] + six, 0, 4095) >> 6 << 5 | limit(c[2] + five, 0, 4095) >> 7);
      }
    }
  }
}

namespace {
struct Point { int light, away; };      // light 0..255, away 0..kGalaxyReach, or -1 outside
inline Point place(const Galaxy& g, int u, int v) {      // u along the disc, v across it, both in 2.83 per pixel
  const int au = u < 0 ? -u : u, av = v < 0 ? -v : v, big = au > av ? au : av, small = au > av ? av : au;
  if (big >= kEdge) return {0, -1};
  const int t = small * g.inverse[big >> 1] >> 8, near = t > 256 ? 256 : t, r = (big << 4) + (big * g.longer[near] >> 5);      // in sixteenths
  if (r >= kEdge * 16) return {0, -1};
  int a = 2 * near + g.bend[near];                   // 4096 to a turn
  if (av > au) a = 1024 - a;
  if (u < 0) a = 2048 - a;
  if (v < 0) a = -a;
  const int i = r >> 5, w = (int16_t)(g.wind[i + 1] - g.wind[i]);
  const int s = (int)(a * 16 + g.wind[i] + (w * (r & 31) >> 5) - g.turn) & 32767, k = s >> 8, m = (k + 1) & (kGalaxyParts - 1), f = s & 255;
  const int ring = r * ((kGalaxyRings - 1) * 65536 / (kEdge * 16)) >> 8, q = ring >> 8, h = ring & 255;
  const uint8_t *in = g.dust[q], *out = g.dust[q + 1];
  const int p = in[k] * 256 + (in[m] - in[k]) * f, o = out[k] * 256 + (out[m] - out[k]) * f;
  return {(p * (256 - h) + o * h) >> 16, i};
}
inline uint16_t brighter(uint16_t a, uint16_t b) {      // every colour by itself
  const int r = (a >> 11) > (b >> 11) ? a >> 11 : b >> 11, m = (a >> 5 & 63) > (b >> 5 & 63) ? a >> 5 & 63 : b >> 5 & 63, l = (a & 31) > (b & 31) ? a & 31 : b & 31;
  return (uint16_t)(r << 11 | m << 5 | l);
}
uint16_t shade(int r, int g, int b, int level) { return (uint16_t)(r * level >> 11 << 11 | g * level >> 10 << 5 | b * level >> 11); }
}  // namespace

void galaxyLine(const Galaxy& g, int y, uint16_t* line) {
  const int sy = 239 - 2 * y, across = 492;      // 256 / 0.52, the disc is seen from the side
  auto tone = [&](int x, int light, int away) -> uint16_t {
    if (away < 0) return 0;
    const int order = (((x ^ y) & 1) << 1 | (y & 1)) * 2 + 1;      // a 2 x 2 pattern
    return g.tones[~(x ^ y) & 1][(g.zone[away] + order) >> 3 < kGalaxyZones ? (g.zone[away] + order) >> 3 : kGalaxyZones - 1][(light + order) >> 3 > 31 ? 31 : (light + order) >> 3];
  };
  Point p = place(g, sy - 239, (sy + 239) * across >> 8);
  for (int x = 0; x < kGalaxyW; x += 2) {      // a pixel between two similar ones gets their average, which saves almost half of the time
    const int sx = 2 * x - 239; const Point n = place(g, sx + 4 + sy, (sy - sx - 4) * across >> 8);
    line[x] = tone(x, p.light, p.away);
    const int change = n.light > p.light ? n.light - p.light : p.light - n.light;
    if (change > 20 || (p.away < 0) != (n.away < 0)) { const Point o = place(g, sx + 2 + sy, (sy - sx - 2) * across >> 8); line[x + 1] = tone(x + 1, o.light, o.away); }
    else line[x + 1] = tone(x + 1, (p.light + n.light) >> 1, (p.away + n.away) >> 1);
    p = n;
  }
  for (int row = y; row >= 0 && row >= y - 1; row--) for (int i = g.first[row]; i != kNone; i = g.next[i]) {
    const bool big = i < kSpots; if (row != y && !big) continue;
    const int m = (int)(mix(i) >> 5 & 127); const uint16_t c = !big ? shade(70 + m, 74 + m, 84 + m, g.level) : i % 3 ? shade(170, 205, 250, g.level) : shade(255, 95, 160, g.level);
    line[g.x[i]] = brighter(line[g.x[i]], c); if (big) line[g.x[i] + 1] = brighter(line[g.x[i] + 1], c);
  }
  for (int n = 0; n < 26; n++) {                       // far stars in the two dark corners, 2 x 2 pixels
    const uint32_t s = mix(n + 900); const int x = s % 238, top = (s >> 9) % 238, off = x + top - 239;
    if ((y != top && y != top + 1) || (off < 128 && off > -128)) continue;
    const int m = n % 3 ? 140 : 255; line[x] = line[x + 1] = shade(m, m, m, g.level);
  }
}
