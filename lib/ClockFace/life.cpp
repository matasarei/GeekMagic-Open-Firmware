#include "life.h"
#include "feed.h"
#ifdef __xtensa__
#pragma GCC optimize("O2")                       // smooth light for every pixel
#endif

namespace {
const uint32_t kStepMs = 500, kFadeMs = 25;
const int kGrow = 255 * kFadeMs / kStepMs + 1;                    // a dot needs one whole step to grow or shrink, so nothing jumps
const int kPatch = 8, kFew = 10, kLow = 60, kCalm = 8;             // size of a new group; fewer births or cells than this for so many steps is calm
uint32_t rnd(Life& l) { uint32_t n = l.noise; n ^= n << 13; n ^= n >> 17; n ^= n << 5; return l.noise = n; }
uint16_t rgb(int r, int g, int b, int level) { level++; return (uint16_t)((r * level >> 8) >> 3 << 11 | (g * level >> 8) >> 2 << 5 | (b * level >> 8) >> 3); }

void sow(Life& l) {                                                // a new group, in the emptiest of some places
  int best = 1000, bx = 0, by = 0;
  for (int i = 0; i < 12; i++) {
    const int x0 = rnd(l) % kLifeN, y0 = rnd(l) % kLifeN; int near = 0;
    for (int k = 0; k < 144; k++) near += l.age[(y0 + k / 12) % kLifeN * kLifeN + (x0 + k % 12) % kLifeN] > 0;
    if (near < best) { best = near; bx = x0 + 2; by = y0 + 2; }
  }
  for (int k = 0; k < kPatch * kPatch; k++) if ((rnd(l) >> 9 & 255) < 100) l.age[(by + k / kPatch) % kLifeN * kLifeN + (bx + k % kPatch) % kLifeN] = 1;
  l.calm = 0; l.sown++;
}
void generation(Life& l) {
  const int n = kLifeN; uint8_t *up = l.before[0], *here = l.before[1]; int births = 0, count = 0;
  for (int x = 0; x < n; x++) { up[x] = l.age[(n - 1) * n + x] > 0; l.first[x] = l.age[x] > 0; }
  for (int y = 0; y < n; y++) {
    uint8_t* row = l.age + y * n; const uint8_t* next = row + n;
    for (int x = 0; x < n; x++) here[x] = row[x] > 0;
    for (int x = 0; x < n; x++) {
      const int a = x ? x - 1 : n - 1, b = x < n - 1 ? x + 1 : 0;
      const int low = y < n - 1 ? (next[a] > 0) + (next[x] > 0) + (next[b] > 0) : l.first[a] + l.first[x] + l.first[b];
      const int near = up[a] + up[x] + up[b] + here[a] + here[b] + low; const bool alive = near == 3 || (near == 2 && here[x]);
      row[x] = !alive ? 0 : row[x] < kLifeOldest ? row[x] + 1 : kLifeOldest;
      births += alive && !here[x]; count += alive;
    }
    uint8_t* t = up; up = here; here = t;
  }
  l.turn = (l.turn + 1) % 12; const bool again = l.past[l.turn] == count; l.past[l.turn] = count;      // blinking shapes repeat within 12 steps
  l.calm = births < kFew || count < kLow || again ? l.calm + 1 : 0;
  if (l.calm >= kCalm) sow(l);
}
// Distance of a pixel from the middle of its cell in 1/16 pixels
const uint8_t kFar[4][4] = {{11, 25, 41, 57}, {25, 34, 47, 61}, {41, 47, 57, 69}, {57, 61, 69, 79}};
}  // namespace

void lifeReset(Life& l, uint32_t seed) {
  l.noise = seed | 1; l.wait = l.fade = 0; for (int i = 0; i < 8; i++) rnd(l);
  for (int i = 0; i < kLifeN * kLifeN; i++) l.age[i] = l.size[i] = l.tone[i] = 0;
  l.calm = l.sown = l.turn = 0; for (uint16_t& p : l.past) p = 0;
  for (int i = 0; i < 3; i++) sow(l);
}
void lifeStep(Life& l, uint32_t ms) {
  if (ms > 200) ms = 200;                                          // after a pause go on calmly
  for (l.fade += ms; l.fade >= kFadeMs; l.fade -= kFadeMs) for (int i = 0; i < kLifeN * kLifeN; i++) {
    const int v = l.size[i];
    if (l.age[i]) { l.size[i] = v < 255 - kGrow ? v + kGrow : 255; l.tone[i] = l.age[i] / 4; }
    else l.size[i] = v > kGrow ? v - kGrow : 0;                     // keeps its colour while it shrinks
  }
  for (l.wait += ms; l.wait >= kStepMs; l.wait -= kStepMs) generation(l);
}
void lifeColours(Life& l, uint8_t level) {
  static const uint8_t kTones[8][3] = {{255, 255, 240}, {255, 253, 180}, {255, 246, 120}, {255, 236, 80}, {255, 224, 55}, {255, 212, 40}, {255, 200, 32}, {255, 190, 28}};      // young to old
  for (int t = 0; t < 8; t++) for (int i = 0; i < 32; i++) l.colours[t][i] = rgb(kTones[t][0] * i / 31, kTones[t][1] * i / 31, kTones[t][2] * i / 31, level);
}
void lifeLine(const Life& l, int y, uint16_t* out) {
  const int part = y % kLifeCell, row = y / kLifeCell * kLifeN; const uint8_t* far = kFar[part < 4 ? 3 - part : part - 4];
  for (int x = 0; x < kLifeN; x++, out += kLifeCell) {
    feedScreen();
    const uint16_t* colours = l.colours[l.tone[row + x]]; const int part8 = l.size[row + x], size = part8 * part8 * (765 - 2 * part8) >> 16, edge = size > 2 ? (size * 38 >> 8) + 32 : 0, bright = size * 32 / 255;      // starts and stops gently
    for (int i = 0; i < 4; i++) { int c = (edge - far[i]) * 2; c = c < 0 ? 0 : c > 31 ? 31 : c; c = c * bright >> 5; out[4 + i] = out[3 - i] = colours[c]; }
  }
}
