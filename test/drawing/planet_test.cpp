// Checks sunrise and sunset against published times, then draws many planets at many times of day.
#include "../../lib/ClockFace/planet.h"
#include <cstdio>
#include <cstdlib>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
static int cross(int day, float lat, float lon, bool rise) {       // first UTC minute at which the sun comes up or goes down
  bool m; for (int t = 0; t < 1440; t++) { int a = planetSun(day, t, lat, lon, m), b = planetSun(day, (t + 1) % 1440, lat, lon, m); if (rise ? a < 0 && b >= 0 : a >= 0 && b < 0) return t; } return -1; }
static bool near(int a, int b) { int d = abs(a - b); return d <= 6 || d >= 1434; }
int main() {
  CHECK(near(cross(172, 51.5f, -0.12f, true), 3 * 60 + 43)); CHECK(near(cross(172, 51.5f, -0.12f, false), 20 * 60 + 21));      // London, 21 June
  CHECK(near(cross(355, 51.5f, -0.12f, true), 8 * 60 + 4)); CHECK(near(cross(355, 51.5f, -0.12f, false), 15 * 60 + 53));       // London, 21 December
  CHECK(near(cross(355, -33.87f, 151.21f, true), 18 * 60 + 41)); CHECK(near(cross(355, -33.87f, 151.21f, false), 9 * 60 + 5)); // Sydney, 21 December
  bool m; for (int day = 1; day <= 366; day++) for (int lat = -90; lat <= 90; lat += 5) for (int lon = -180; lon <= 180; lon += 45) for (int t = 0; t < 1440; t += 31) { int s = planetSun(day, t, lat, lon, m); CHECK(s >= -256 && s <= 256); }
  int most = 0; for (int t = 0; t < 1440; t++) { int s = planetSun(80, t, 45, 30, m); if (s > most) most = s; } CHECK(most >= 254);
  static Planet p; planetReset(p, 1, 0); auto land = [](int lon, int lat) { return p.map[(90 - lat) * kMapH / 180 * kMapW + (lon + 180) * kMapW / 360] > 132; };
  CHECK(land(20, 0) && land(8, 23) && land(5, 20) && land(131, -25) && land(-100, 45) && land(135, -25) && land(90, 60) && land(0, -85) && !land(-30, 0) && !land(-150, 0) && !land(80, -30));
  static uint16_t line[kPlanetW + 8]; int least = 100, top = 0;
  for (uint32_t seed = 0; seed < 60; seed++) {
    planetReset(p, seed * 7919, (int)seed * 6 - 180); long land = 0; for (uint8_t h : p.map) { land += h > 132; CHECK(h < 250); }
    int share = land * 100 / (kMapW * kMapH); least = share < least ? share : least; top = share > top ? share : top;
    for (int sun = -256; sun <= 256; sun += 64) for (int half = 0; half < 2; half++) {
      planetStep(p, 200, sun, half, sun == 0 ? 0 : 255); for (int i = 0; i < 40; i++) planetStep(p, 60000, sun, half, sun == 0 ? 0 : 255);
      long lit = 0; for (int y = 0; y < kPlanetW; y++) {
        for (uint16_t& v : line) v = 0xABCD;
        planetLine(p, y, line); for (int x = 0; x < kPlanetW; x++) lit += line[x] != 0; for (int x = kPlanetW; x < kPlanetW + 8; x++) CHECK(line[x] == 0xABCD);
      }
      CHECK(sun == 0 ? lit == 0 : lit > 39000 && lit < 47000);
    }
  }
  CHECK(least >= 30 && top <= 36);      // the flat map of the Earth has a third of land
  printf("planet: %s, %ld checks, land %d to %d%%\n", bad ? "FAILED" : "all passed", checks, least, top); return bad != 0;
}
