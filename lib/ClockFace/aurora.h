// Northern lights over a lake, on the full 240 x 240 screen. Portable like scene.h. Each curtain is a folded sheet of light
// in space, cut into vertical rays. Every line of the screen adds up the rays that cross it, so folds that overlap get brighter.
#pragma once
#include <stdint.h>

const int kAuroraW = 240, kColumns = kAuroraW / 2, kCurtains = 2, kRays = 290, kSkyStars = 34;
struct Ray { int16_t x, foot; uint16_t scale; uint8_t power; };      // x in 1/4 columns; foot is the row of the lower edge
struct Aurora {
  uint32_t noise, ms; uint8_t level, glow, rowOf;
  Ray rays[kCurtains * kRays];
  uint8_t trees[kAuroraW], lattice[256], tone[256], stars[kSkyStars][2];
  uint8_t row[(kColumns + 1) * 3];                    // colours of the rows being drawn
};
void auroraReset(Aurora& a, uint32_t seed);
void auroraStep(Aurora& a, uint32_t elapsedMs);
void auroraLine(Aurora& a, int y, uint16_t* out);        // 240 pixels RGB565
