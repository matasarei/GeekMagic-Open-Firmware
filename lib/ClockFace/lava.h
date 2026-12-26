// A lava lamp on the full 240 x 240 screen. Portable like scene.h. The wax takes up heat at the bottom, rises, cools at the top
// and sinks. Each blob is a soft field; where the fields add up to enough there is wax, so blobs melt together and part again.
#pragma once
#include <stdint.h>

const int kLavaW = 240, kBlobs = 7, kBubbles = 5, kLavaGrid = 62;     // the field is known at every fourth pixel
struct Lava {
  struct Blob { float x, y, vx, vy, heat, r, pace; } blobs[kBlobs];
  struct Bubble { int x, y; uint16_t speed, sway; uint8_t r; } bubbles[kBubbles];      // smaller ones, in 1/256 pixels; they rise behind the wax
  uint32_t noise;
  uint8_t level, band, height[257]; uint16_t root[194], tones[4][128];                            // four versions of every colour, mixed finely, so dimming shows no steps
  uint8_t solid[kLavaW];
  int16_t field[kLavaGrid][kLavaGrid];
  struct Node { int v, x, y; } row[kLavaGrid];          // the field and its slope along the line being drawn
};
void lavaReset(Lava& l, uint32_t seed);
void lavaStep(Lava& l, uint32_t elapsedMs);
void lavaLine(Lava& l, int y, uint16_t* out);           // 240 pixels RGB565, lines from top to bottom
