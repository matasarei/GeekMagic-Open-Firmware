// Runs for hours: stays in bounds, never empty and never full, every blob keeps circulating, moves without jumps, and obeys dimming.
#include "../../lib/ClockFace/lava.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
int main() {
  static Lava a; static uint16_t line[kLavaW + 8]; long frames = 0, all = 0, least = 99999, most = 0; float jump = 0, fast = 0; long slowest = 0, gaps = 0, lumps = 0;
  for (uint32_t seed : {0u, 1u, 77u, 4242u, 4294967295u}) {
    lavaReset(a, seed); int trips[kBlobs] = {}; long since[kBlobs] = {}; bool up[kBlobs] = {};
    for (int i = 0; i < 40000; i++) {
      float x[kBlobs], y[kBlobs]; for (int k = 0; k < kBlobs; k++) { x[k] = a.blobs[k].x; y[k] = a.blobs[k].y; }
      lavaStep(a, i % 5000 == 4999 ? 60000 : 50);
      for (int k = 0; k < kBlobs; k++) {
        const auto& b = a.blobs[k]; CHECK(std::isfinite(b.x + b.y) && b.x > b.r && b.x < 240 - b.r && b.y >= b.r - 1 && b.y <= 222);
        const float d = hypotf(b.x - x[k], b.y - y[k]); jump = d > jump ? d : jump; fast = fabsf(b.vy) > fast ? fabsf(b.vy) : fast;
        if (up[k] ? b.y > 165 : b.y < 85) { up[k] = !up[k]; trips[k]++; if (trips[k] > 2 && i - since[k] > slowest) slowest = i - since[k]; since[k] = i; }
      }
      for (const auto& b : a.bubbles) CHECK(b.r >= 11 && b.r <= 17 && b.x >= 20 * 256 && b.x < 220 * 256 && b.y >= -b.r * 256 && b.y <= 258 * 256);
      if (i % 50) continue;
      long wax = 0, part[3] = {}; for (int y2 = 0; y2 < kLavaW; y2++) { static uint16_t twice[kLavaW]; for (uint16_t& p : line) p = 0x5432; lavaLine(a, y2, line); for (int k = 0; k < kLavaW; k++) twice[k] = line[k]; for (uint16_t& p : line) p = 0xABCD; lavaLine(a, y2, line); for (int x2 = 0; x2 < kLavaW; x2++) { CHECK(line[x2] == twice[x2]); wax += line[x2] != 0; part[y2 / 80] += line[x2] != 0; } for (int x2 = kLavaW; x2 < kLavaW + 8; x2++) CHECK(line[x2] == 0xABCD); }
      if (i > 500) { for (long p : part) if (p < 1500) { gaps++; break; }
        int group[kBlobs]; for (int k = 0; k < kBlobs; k++) group[k] = k;      // blobs whose wax hangs together
        for (int r = 0; r < kBlobs; r++) for (int p = 0; p < kBlobs; p++) for (int q = 0; q < kBlobs; q++) if (group[p] < group[q] && hypotf(a.blobs[p].x - a.blobs[q].x, a.blobs[p].y - a.blobs[q].y) < (a.blobs[p].r + a.blobs[q].r) * 1.14f) group[q] = group[p];
        int big = 0; for (int p = 0; p < kBlobs; p++) { int n = 0; for (int g : group) n += g == p; big = n > big ? n : big; } lumps += big > 3;
        frames++; all += wax; least = wax < least ? wax : least; most = wax > most ? wax : most; }
    }
    for (int t : trips) CHECK(t > 30);
    a.level = 0; for (int y = 0; y < kLavaW; y++) { lavaLine(a, y, line); for (int x = 0; x < kLavaW; x++) CHECK(line[x] == 0); }
  }
  CHECK(least > 8000 && most < 40000 && jump < 4 && gaps * 100 < frames * 5 && lumps * 100 < frames * 20);      // upper, middle and lower part: hardly ever one of them nearly empty
  printf("lava: %s, %ld checks, wax %ld%% on average, %ld to %ld%%, a blob moves at most %.1f pixels, %.0f per second, longest way %ld s, a gap %.1f%% and a big lump %.1f%% of the time\n", bad ? "FAILED" : "all passed", checks, all / frames * 100 / 57600, least * 100 / 57600, most * 100 / 57600, jump, fast, slowest / 20, gaps * 100.0 / frames, lumps * 100.0 / frames); return bad != 0;
}
