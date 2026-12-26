#include "aurora.h"
#include "feed.h"

namespace {
const int kShore = 184;                                // the row where the lake begins
// How bright a ray is from its foot upwards: a sharp lower edge, then a long fade; violet has a thin seam below and glows high up
// Violet is in the upper 16 bits, green in the lower ones, so one multiplication does both
const uint32_t kLight[128] = {0,1114119,1835035,2752567,3801178,4849792,5570725,5898440,5701860,5046520,4129023,3145974,2293997,1769700,1376476,1245396,1179852,1245381,1376446,1441975,1638577,1769642,1835172,2097310,2228377,2359443,2556046,2752649,2949252,3145855,3342459,3539062,3801202,3997806,4194410,4456550,4653155,4915295,5111900,5374041,5570646,5832787,6029392,6291533,6488138,6684744,6881349,7012419,7209024,7340094,7471164,7667770,7733304,7864374,7929908,7995442,7995441,8060975,8060973,8060972,7995434,7995433,7929896,7864358,7733285,7667748,7471139,7340065,7208992,7012383,6881310,6684701,6488092,6291483,6029338,5832730,5570585,5373976,5111831,4915222,4653078,4456469,4194324,3997716,3801107,3538962,3342354,3145745,2949137,2752528,2555920,2359311,2228239,2097166,1835022,1769485,1638413,1441805,1376268,1179660,1114123,983051,917515,851978,720906,655370,589834,524297,458761,393225,327688,262152,196616,196616,131079,131079,65543,65543,6,5,4,4,3,2,2,1,1,0};
const int16_t kSin[65] = {0,6,13,19,25,31,38,44,50,56,62,68,74,80,86,92,98,104,109,115,121,126,132,137,142,147,152,157,162,167,172,177,181,185,190,194,198,202,206,209,213,216,220,223,226,229,231,234,237,239,241,243,245,247,248,250,251,252,253,254,255,255,256,256,256};
// Sine with 65536 steps per turn, -4096..4096, smooth between the entries
int wave(uint32_t a) {
  const int part = a >> 14 & 3, at = a & 16383, k = part & 1 ? 16384 - at : at, i = k >> 8, f = k & 255, v = i > 63 ? 256 * 256 : kSin[i] * (256 - f) + kSin[i + 1] * f;
  return part & 2 ? -(v >> 4) : v >> 4;
}
uint32_t rnd(Aurora& a, uint32_t n) { uint32_t v = a.noise; v ^= v << 13; v ^= v >> 17; v ^= v << 5; a.noise = v; return v % n; }
int noise1(const Aurora& a, uint32_t x) {              // 0..255, x in 1/256 cells
  const int i = x >> 8 & 255, f = x & 255, k = f * f * (768 - 2 * f) >> 16; return (a.lattice[i] * (256 - k) + a.lattice[(i + 1) & 255] * k) >> 8;
}
uint32_t turn(uint32_t ms, uint32_t perSecond) { return (uint32_t)((uint64_t)ms * perSecond / 1000); }

void bend(Aurora& a) {                                 // where every ray of every curtain stands now
  const uint32_t ms = a.ms; int sum = 0;
  for (int c = 0; c < kCurtains; c++) {
    const uint32_t shift = c * 23000;
    const int swell = 150 + (wave(turn(ms, 2300) + shift * 2) * 60 >> 12) + (noise1(a, turn(ms, 90) + c * 9000) - 128) / 3;      // the whole curtain gets brighter and weaker
    for (int i = 0; i < kRays; i++) {
      const uint32_t u = i * 371;                      // along the curtain
      // A place on the ground: folds of three sizes, each one wandering at its own speed
      const int side = (i - kRays / 2) * 17 + (wave(u * 5 / 4 + turn(ms, 1500) + shift) * 520 >> 12) + (wave(u * 3 - turn(ms, 2600) + shift) * 260 >> 12) + (wave(u * 7 + turn(ms, 4300)) * 70 >> 12);
      const int depth = 1500 + c * 650 + (wave(u + turn(ms, 1100) + shift + 16384) * 420 >> 12) + (wave(u * 3 - turn(ms, 2600) + shift + 16384) * 230 >> 12);
      const int near = 1024 * 1024 / depth;            // 1/1024: perspective
      Ray& r = a.rays[c * kRays + i];
      r.x = (int16_t)((kColumns * 8 + (side * near >> 10) * 15 / 16) >> 2);
      r.foot = (int16_t)(kShore + 14 - (212 * near >> 10) + (wave(u * 2 + turn(ms, 900)) * 5 >> 12) + c * 24);
      const int ripple = noise1(a, u / 7 + turn(ms, 420) + c * 7777) * 3 + noise1(a, u * 2 / 5 - turn(ms, 900) + c * 3333), fine = noise1(a, u + turn(ms, 1700));      // 0..1020
      int power = (ripple - 330) * swell >> 9; power = power < 10 ? 10 : power; power = power * (170 + fine / 2) >> 8;
      const int edge = i < 32 ? i : i > kRays - 33 ? kRays - 1 - i : 32; power = power * edge >> 5; power = power > 255 ? 255 : power;
      const int tall = (70 + ripple / 9 + fine / 8) * near >> 10; r.scale = (uint16_t)(118 * 256 / (tall < 16 ? 16 : tall));
      r.power = (uint8_t)power; sum += power;
    }
  }
  sum /= kCurtains * kRays; a.glow = (uint8_t)(sum > 100 ? 100 : sum < 45 ? 45 : sum);
}
}  // namespace

void auroraReset(Aurora& a, uint32_t seed) {
  a.noise = seed | 1; a.ms = rnd(a, 1000000); for (uint8_t& v : a.lattice) v = rnd(a, 256);
  for (int i = 0; i < 256; i++) { const int v = i * 8; a.tone[i] = (uint8_t)(255 * v / (v + 330) * 1190 / 1024 > 255 ? 255 : 255 * v / (v + 330) * 1190 / 1024); }      // adds up without a hard limit
  for (int x = 0; x < kAuroraW; x++) a.trees[x] = 3 + noise1(a, x * 14) / 40;
  for (int x = -4; x < kAuroraW + 4;) {                // firs of different heights
    const int side = x < 120 ? 120 - x : x - 120, tall = 9 + side / 8 + rnd(a, 10), half = tall * 3 / 10 + 1;
    for (int d = -half; d <= half; d++) { const int far = d < 0 ? -d : d, h = tall - far * tall / (half + 1) - (far % 3 == 1 ? 2 : 0); if (x + d >= 0 && x + d < kAuroraW && h > a.trees[x + d]) a.trees[x + d] = (uint8_t)h; }
    x += 3 + half + rnd(a, 9);
  }
  for (auto& star : a.stars) { star[0] = 2 + rnd(a, 236); star[1] = 2 + rnd(a, 150); }
  a.rowOf = 255; bend(a);
}
void auroraStep(Aurora& a, uint32_t ms) { a.ms += ms > 100 ? 100 : ms; a.rowOf = 255; bend(a); }

// The colours of a pair of rows. The light changes slowly from top to bottom, so two rows can share the work.
static void addLight(Aurora& a, int y) {
  const bool lake = y >= kShore; const int below = y - kShore, sky = lake ? kShore - 1 - below * 3 : y;      // the lake shows the sky upside down
  uint32_t light[kColumns + 6] = {};
  const int ripple = lake ? (wave(below * 9000 + turn(a.ms, 30000)) + wave(below * 5200 - turn(a.ms, 21000))) * (4 + below / 4) >> 14 : 0;
  const Ray* r = a.rays; const Ray* const end = r + kCurtains * kRays; const int base = 10 * 256;
  while (r < end) {
    feedScreen();
    for (int i = 0; i < 10; i++, r++) {
      const uint32_t at = base + (r->foot - sky) * r->scale, place = r->x + ripple; if (at >= 127 * 256 || place >= kColumns * 4) continue;
      const uint32_t both = kLight[at >> 8] * r->power >> 8 & 0x00FF00FF, f = place & 3; uint32_t* to = light + (place >> 2) + 2;
      to[0] += both * (4 - f); to[1] += both * f;
    }
  }
  const int high = kShore - sky, haze = high < 90 ? (90 - high) * (90 - high) * a.glow / 900 : 0;      // a glow above the horizon
  const int bright = (a.level + 1) * (lake ? 150 : 256) >> 8, hr = haze * 10, hg = haze * 110, hb = haze * 60;
  uint8_t* rgb = a.row; const uint8_t* tone = a.tone;
  for (int c = 0; c < kColumns; c++) {                 // soft between the rays
    const uint32_t *l = light + c, l0 = l[0], l1 = l[1], l2 = l[2], l3 = l[3], l4 = l[4];
    const int g = (int)(((l0 & 0xFFFF) + (l4 & 0xFFFF) + ((l1 & 0xFFFF) + (l3 & 0xFFFF)) * 3 + (l2 & 0xFFFF) * 4) >> 3), v = (int)(((l0 >> 16) + (l4 >> 16) + ((l1 >> 16) + (l3 >> 16)) * 3 + (l2 >> 16) * 4) >> 4);
    const int r1 = (g * 24 + v * 260 + hr) >> 11, g1 = (g * 330 + v * 14 + hg) >> 11, b1 = (g * 66 + v * 400 + hb) >> 11;
    *rgb++ = tone[r1 > 255 ? 255 : r1] * bright >> 8; *rgb++ = tone[g1 > 255 ? 255 : g1] * bright >> 8; *rgb++ = tone[b1 > 255 ? 255 : b1] * bright >> 8;
    if (c % 8 == 0) feedScreen();
  }
  for (int i = 0; i < 3; i++) rgb[i] = rgb[i - 3];
}
void auroraLine(Aurora& a, int y, uint16_t* out) {
  if (!(y & 1) || a.rowOf != y >> 1) { addLight(a, y & ~1); a.rowOf = (uint8_t)(y >> 1); }
  static const uint8_t dither[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}}; const uint8_t* grain = dither[y & 3];
  const uint8_t* p = a.row; const auto pack = [](int r, int g, int b, int d) {
    r += d >> 1; g += d >> 2; b += d >> 1; if ((r | g | b) > 255) { r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b; }
    return (uint16_t)((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3);
  };
  for (int x = 0; x < kAuroraW; x += 2, p += 3) {
    out[x] = pack(p[0], p[1], p[2], grain[x & 3]); out[x + 1] = pack((p[0] + p[3]) >> 1, (p[1] + p[4]) >> 1, (p[2] + p[5]) >> 1, grain[(x & 3) + 1]);
    if (x % 16 == 0) feedScreen();
  }
  const int below = y - kShore, tall = below < 0 ? -below : below * 3;
  if (tall < 64) for (int x = 0; x < kAuroraW; x++) if (below < 0 ? tall <= a.trees[x] : tall < a.trees[x]) out[x] = 0;      // black firs before the light
  if (below < 0) for (uint32_t i = 0; i < kSkyStars; i++) {
    const int x = a.stars[i][0], top = a.stars[i][1]; const bool big = (i & 3) == 0; if (y != top && (y != top + 1 || !big)) continue;
    const int light = (170 + (wave(turn(a.ms, 20000 + x * 90) + x * 7000) * 80 >> 12)) * (a.level + 1) >> 8;
    for (int k = x; k < x + (big ? 2 : 1); k++) if ((out[k] >> 5 & 63) < 30) out[k] = (uint16_t)(light >> 3 << 11 | light >> 2 << 5 | light >> 3);
  }
}
