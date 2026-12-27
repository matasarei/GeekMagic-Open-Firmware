// Checks the galaxy: the borders of the memory, size on the screen, turning, no dark holes in the arms, dimming.
#include "../../lib/ClockFace/galaxy.h"
#include "../../lib/ClockFace/scene.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
static struct { uint8_t before[64]; Galaxy g; uint8_t after[64]; } M;
int main() {
  Galaxy& g = M.g; static uint16_t line[256], last[240][240]; CHECK(sizeof(Galaxy) <= (size_t)kBufBytes);
  for (uint32_t seed : {0u, 1u, 7919u, 123456789u, 4294967295u}) {
    memset(&M, 0xA5, sizeof M); galaxyReset(g, seed); galaxyColours(g, 255);
    int steep = 0; for (int q = 6; q < kGalaxyRings; q++) for (int s = 0; s < kGalaxyParts; s++) steep += abs(g.dust[q][s] - g.dust[q][(s + 1) % kGalaxyParts]) > 175;
    CHECK(steep == 0);                                  // an overflow would show as a dark line in an arm
    long lit = 0, moved = 0; int low = 1 << 30, high = 0; const uint32_t before = g.turn; int time = 0;
    for (int f = 0; f < 500; f++) {
      const int ms = f % 100 == 99 ? 60000 : 80; galaxyStep(g, ms); time += ms > 200 ? 200 : ms; galaxyColours(g, 255); int now = 0;
      for (int y = 0; y < 240; y++) {
        for (uint16_t& p : line) p = 0xABCD;
        galaxyLine(g, y, line); for (int x = 240; x < 256; x++) CHECK(line[x] == 0xABCD);
        for (int x = 0; x < 240; x++) { now += line[x] != 0; moved += line[x] != last[y][x]; last[y][x] = line[x]; }
      }
      CHECK(last[120][120] != 0 && last[20][20] != 0xABCD); lit += now; if (now < low) low = now; if (now > high) high = now;
    }
    const float turns = (g.turn - before) / 65536.f, want = time / 40000.f; CHECK(turns > want * 0.98f && turns < want * 1.02f);
    CHECK(low > 57600 * 30 / 100 && high < 57600 * 75 / 100); CHECK(moved > 500L * 4000);
    if (!seed) printf("galaxy: light on %.0f%% of the screen, %ld pixels change per picture\n", lit / 500. / 576, moved / 500);
    galaxyColours(g, 0); for (int y = 0; y < 240; y++) { galaxyLine(g, y, line); for (int x = 0; x < 240; x++) CHECK(line[x] == 0); }
    g.orbit = 4294960000u; g.turn = 4294960000u; for (int f = 0; f < 200; f++) { galaxyStep(g, 80); for (int y = 0; y < 240; y++) galaxyLine(g, y, line); }      // after weeks
    for (int i = 0; i < 64; i++) CHECK(M.before[i] == 0xA5 && M.after[i] == 0xA5);
  }
  printf("%s, %ld checks\n", bad ? "FAILED" : "galaxy: all passed", checks); return bad != 0;
}
