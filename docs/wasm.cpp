// The clock's own drawing code for the browser: every picture ends up in out[], 240 x 240 RGB565.
#include "../lib/ClockFace/scene.h"
#include "../lib/ClockFace/galaxy.h"
#include "../lib/ClockFace/lava.h"
#include "../lib/ClockFace/planet.h"
#include <math.h>
#define X extern "C" __attribute__((visibility("default")))
static State S; static uint8_t buf[kBufBytes]; static uint16_t out[240 * 240];
static Galaxy galaxy; static Lava lava; static Planet planet;
static void blit(int y0, const uint16_t* p) { for (int i = 0; i < 240 * 120; i++) out[y0 * 240 + i] = p[(buf[i >> 1] >> ((i & 1) * 4)) & 15]; }
X uint16_t* clock_frame(uint32_t ms, int y, int mo, int d, int h, int mi, int temp, int wmo, int wind, int day, int hol, int level, int warm) {
  S.ms = ms; S.year = y; S.month = mo; S.day = d; S.hour = h; S.minute = mi; S.temp = temp; S.wmo = wmo; S.wind = wind;
  S.isDay = day; S.holiday = (Holiday)hol; S.level = level; S.warmth = warm; S.easter = EASTER_BOTH;
  uint16_t p[16]; drawScene(S, buf); scenePalette(S, p); blit(0, p); drawClock(S, buf); clockPalette(S, p); blit(120, p); return out; }
X void demo_start(int which, uint32_t seed, float lon) { if (which == 0) planetReset(planet, seed, lon); if (which == 1) lavaReset(lava, seed); if (which == 2) galaxyReset(galaxy, seed); }
// time: 0 midnight, 0.5 noon. The clock itself follows the real sun; here a day passes quickly, so the light is set in finer steps than planetSun() has.
X uint16_t* demo_frame(int which, uint32_t elapsed, float time, int level) {
  if (which == 0) { const float h = -cosf(time * 6.2831853f), sun = h >= 0 ? 256 * h : h < -0.2f ? -256 : 1280 * h, side = sqrtf(65536 - sun * sun);
    planetStep(planet, elapsed, (int)sun, time < 0.5f, level); planet.sunZ = (int16_t)lroundf(sun); planet.sunX = (int16_t)lroundf(time < 0.5f ? side : -side); }
  if (which == 1) { lava.level = level; lavaStep(lava, elapsed); }
  if (which == 2) { galaxyColours(galaxy, level); galaxyStep(galaxy, elapsed); }
  for (int y = 0; y < 240; y++) { uint16_t* l = out + y * 240; if (which == 0) planetLine(planet, y, l); if (which == 1) lavaLine(lava, y, l); if (which == 2) galaxyLine(galaxy, y, l); }
  return out; }
