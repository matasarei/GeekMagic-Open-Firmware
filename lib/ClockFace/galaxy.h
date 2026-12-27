// A spiral galaxy that lies along the diagonal of the full 240 x 240 screen. Portable like scene.h. The arms turn as one pattern
// with their ends behind; the single stars run on their own orbits, faster near the middle.
#pragma once
#include <stdint.h>

const int kGalaxyW = 240, kGalaxyRings = 72, kGalaxyParts = 128, kGalaxyReach = 224, kGalaxyZones = 20, kGalaxyLights = 32, kGalaxyStars = 230;

struct Galaxy {
  uint8_t dust[kGalaxyRings][kGalaxyParts];      // half a turn, both halves are alike; wound up, so an arm is one column
  uint16_t inverse[kGalaxyReach], wind[kGalaxyReach + 1];      // 1 / distance; how far the arms are wound there, 65536 to a turn
  uint8_t bend[257], longer[257];                // for distance and direction without divisions
  uint8_t zone[kGalaxyReach + 1];                // colour by distance, in eighths
  uint16_t tones[2][kGalaxyZones][kGalaxyLights];
  uint8_t first[240], next[kGalaxyStars], x[kGalaxyStars];      // the stars of every line
  uint32_t turn, orbit, seed; uint8_t level;
};

void galaxyReset(Galaxy&, uint32_t seed);
void galaxyStep(Galaxy&, uint32_t elapsedMs);
void galaxyColours(Galaxy&, uint8_t level);      // level 0..255 as in State
void galaxyLine(const Galaxy&, int y, uint16_t* line);
