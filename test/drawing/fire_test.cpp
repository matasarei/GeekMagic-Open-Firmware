// Burns for ten simulated minutes per seed: stays in bounds, never goes out, keeps the flame off the top edge, shows sparks, obeys dimming.
#include "../../lib/ClockFace/fire.h"
#include <cstdio>
#include <initializer_list>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
int main() {
  static Fire f; static uint16_t line[kFireW + 8]; int highest = kFireW; long topLit = 0, frames = 0, sparkling = 0, shooting = 0; static uint16_t plain[kFireW];
  for (uint32_t seed : {0u, 1u, 77u, 4294967295u}) {
    fireReset(f, seed); fireColours(f, 255); CHECK(f.colours[0] == 0);
    for (int i = 0; i < 12000; i++) {
      fireStep(f, i % 500 == 499 ? 60000 : 50); if (i % 20 || i < 100) continue;
      frames++; long lit = 0, spark = 0; static Fire calm; calm = f; for (Spark& k : calm.sparks) k.life = 0; for (Shot& k : calm.shots) k.life = 0;       // the flame alone
      for (int y = 0; y < kFireW; y++) {
        for (uint16_t& p : line) p = 0xABCD;
        fireLine(f, y, line); int n = 0; for (int x = 0; x < kFireW; x++) n += line[x] != 0;
        for (int x = kFireW; x < kFireW + 8; x++) CHECK(line[x] == 0xABCD);
        lit += n; fireLine(calm, y, plain); n = 0; for (int x = 0; x < kFireW; x++) { n += plain[x] != 0; spark += plain[x] != line[x]; }
        if (n && y < highest) highest = y; if (y < 6) topLit += n > 0;
      }
      for (const Shot& k : f.shots) if (k.life > 0 && k.free && k.y > 0) { shooting++; break; }      // a thin one in sight
      CHECK(lit > 5000 && lit < 52000); sparkling += spark >= 60;      // at least two good ones
    }
    fireColours(f, 0); for (int y = 0; y < kFireW; y++) { fireLine(f, y, line); for (int x = 0; x < kFireW; x++) CHECK(line[x] == 0); }
  }
  CHECK(topLit * 100 < frames * 6 * 5); CHECK(sparkling * 100 > frames * 70); CHECK(shooting * 100 > frames * 15 && shooting * 100 < frames * 60);
  printf("fire: %s, %ld checks, highest flame at line %d, top edge lit in %ld of %ld lines, sparks in %ld%% and thin ones in %ld%% of the pictures\n", bad ? "FAILED" : "all passed", checks, highest, topLit, frames * 6, sparkling * 100 / frames, shooting * 100 / frames); return bad != 0;
}
