// Conway's Game of Life on the full 240 x 240 screen. Portable like scene.h. The edges are joined. Cells are
// round dots that grow when they are born and shrink when they die. When only a
// few islands are left, a small new group appears in an empty place, so the world neither ends nor starts over.
#pragma once
#include <stdint.h>

const int kLifeN = 30, kLifeCell = 8, kLifeW = kLifeN * kLifeCell, kLifeOldest = 31;
struct Life {
  uint8_t age[kLifeN * kLifeN];          // 0 dead, 1..kLifeOldest alive
  uint8_t size[kLifeN * kLifeN], tone[kLifeN * kLifeN];       // of the dots; the tone goes from young to old
  uint8_t before[2][kLifeN], first[kLifeN];
  uint16_t colours[8][32];
  uint16_t past[12], turn;               // number of cells in the last steps
  uint16_t calm, sown;                   // steps with little happening, and groups added so far
  uint32_t noise, wait, fade;
};

void lifeReset(Life& l, uint32_t seed);
void lifeStep(Life& l, uint32_t elapsedMs);
void lifeColours(Life& l, uint8_t level);         // level 0..255 as in State
void lifeLine(const Life& l, int y, uint16_t* out);   // 240 pixels RGB565
