// The turning Earth on the full 240 x 240 screen. Portable like scene.h. The sun moves with the local time:
// full light at noon, a shadow crossing over towards sunset, and moonlight with city lights from evening until morning.
// The screen is see-through where it is black, so the night side keeps a hint of dark blue.
#pragma once
#include <stdint.h>

const int kPlanetW = 240, kPlanetR = 112, kMapW = 128, kMapH = 64, kStars = 26;
struct Planet {
  uint8_t map[kMapH * kMapW];                    // below 132 sea, above it land from green to desert
  uint8_t clouds[kMapH / 2 * kMapW / 2], towns[kMapH * kMapW / 8];
  uint8_t colours[256][3], angle[256], depth[1025];
  uint16_t widen[257];
  uint32_t spin;                                 // ms
  uint8_t starX[kStars], starY[kStars];
  int16_t turn, drift;                           // of the ground and the clouds, 1024 per turn
  int16_t start;                                 // longitude in the middle at the beginning, 1024 per turn
  int16_t sunX, sunZ;                            // direction of the light, 256 = towards the viewer
  uint8_t level;
};

/** Whether there is land here: lon 0..1023 eastwards from 180 degrees west, lat 0..511 from north to south. */
bool earthLand(int lon, int lat);

/** Where the light comes from: 256 at noon, about 0 at sunrise and sunset, -256 at night. Negative longitude is west. */
int planetSun(int dayOfYear, int utcMinute, float lat, float lon, bool& morning);

void planetReset(Planet& p, uint32_t seed, float lon);   // the seed only changes the clouds
void planetStep(Planet& p, uint32_t elapsedMs, int sun, bool morning, uint8_t level);
void planetLine(const Planet& p, int y, uint16_t* out);   // 240 pixels RGB565
