// Fire on the full 240 x 240 screen. Portable like scene.h. The flame is moving noise cut into the shape of a flame,
// on a coarse 80 x 80 grid that is smoothed to full size line by line. Sparks are drawn at full size.
#pragma once
#include <stdint.h>

const int kFireGrid = 80, kFireScale = 3, kFireW = kFireGrid * kFireScale, kSparks = 7, kShots = 4, kShotW = 3, kShotH = 10;
struct Spark { int32_t x, y; int16_t vx, vy; int16_t life; };      // 1/256 pixels, 1/256 pixels per ms, ms
struct Shot : Spark { bool free; };                                 // a fast thin one; free: has left the flame, so it can be seen
struct Fire {
  uint16_t colours[256];
  uint32_t noise, ms, age;
  uint8_t level;
  Spark sparks[kSparks];
  Shot shots[kShots];
  uint8_t lattice[32 * 32];
  uint8_t heat[(kFireGrid + 1) * kFireGrid];
};

void fireReset(Fire& f, uint32_t seed);
void fireStep(Fire& f, uint32_t elapsedMs);
void fireColours(Fire& f, uint8_t level);         // level 0..255 as in State
void fireLine(const Fire& f, int y, uint16_t* out);   // 240 pixels RGB565
