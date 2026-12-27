// Shines for hours: stays in bounds, never goes dark or fills the whole sky, moves without jumps, and obeys dimming.
#include "../../lib/ClockFace/aurora.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
int main() {
  static Aurora a; static uint16_t line[kAuroraW + 8]; long frames = 0, all = 0, least = 99999, most = 0; int jump = 0;
  for (uint32_t seed : {0u, 1u, 77u, 4242u, 4294967295u}) {
    auroraReset(a, seed); a.level = 255;
    for (int i = 0; i < 30000; i++) {
      static Ray was[kCurtains * kRays]; for (int k = 0; k < kCurtains * kRays; k++) was[k] = a.rays[k];
      auroraStep(a, i % 5000 == 4999 ? 60000 : 50);
      for (int k = 0; k < kCurtains * kRays; k++) { const int d = abs(a.rays[k].x - was[k].x) / 2 + abs(a.rays[k].foot - was[k].foot); jump = d > jump ? d : jump; }
      if (i % 100) continue;
      long bright = 0; for (int y = 0; y < kAuroraW; y++) { for (uint16_t& p : line) p = 0xABCD; auroraLine(a, y, line); for (int x = 0; x < kAuroraW; x++) bright += (line[x] >> 5 & 63) > 24; for (int x = kAuroraW; x < kAuroraW + 8; x++) CHECK(line[x] == 0xABCD); }
      frames++; all += bright; least = bright < least ? bright : least; most = bright > most ? bright : most;
    }
    a.level = 0; for (int y = 0; y < kAuroraW; y++) { auroraLine(a, y, line); for (int x = 0; x < kAuroraW; x++) CHECK(line[x] == 0); }
  }
  CHECK(least > 1500 && most < 40000 && jump < 6);
  printf("aurora: %s, %ld checks, bright part %ld%% on average, %ld to %ld%%, a ray moves at most %d pixels\n", bad ? "FAILED" : "all passed", checks, all / frames * 100 / 57600, least * 100 / 57600, most * 100 / 57600, jump); return bad != 0;
}
