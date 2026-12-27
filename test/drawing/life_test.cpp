// Compares the world with a plain Game of Life, checks that it never dies out or stands still, and dimming and bounds.
#include "../../lib/ClockFace/life.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
static Life l; static bool a[kLifeN][kLifeN];
static void take() { for (int i = 0; i < kLifeN * kLifeN; i++) a[i / kLifeN][i % kLifeN] = l.age[i] > 0; }
int main() {
  const int n = kLifeN; static uint16_t line[kLifeW + 8]; long steps = 0, empty = 0;  long groups = 0, cells = 0; int bare = 0, barest = 0, most = 0, longest = 0, fewest = 100, seen[100] = {};
  for (uint32_t seed : {0u, 1u, 77u, 4242u, 4294967295u}) {
    lifeReset(l, seed); lifeColours(l, 255); take(); int still = 0, first = 0; for (uint8_t s : l.age) first += s > 0; CHECK(first > 30 && first < 130);
    for (int g = 0; g < 9000; g++) {
      const uint16_t was = l.sown; for (int i = 0; i < 4; i++) lifeStep(l, 125); static bool b[kLifeN][kLifeN]; int alive = 0;
      for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { int c = 0; for (int dy = -1; dy < 2; dy++) for (int dx = -1; dx < 2; dx++) if (dx || dy) c += a[(y + dy + n) % n][(x + dx + n) % n]; b[y][x] = c == 3 || (c == 2 && a[y][x]); }
      take(); steps++; if (l.sown == was) CHECK(!memcmp(a, b, sizeof a)); else { groups++; for (int i = 0; i < n * n; i++) CHECK(a[i / n][i % n] || !b[i / n][i % n]); }
      still = l.sown == was ? still + 1 : 0; longest = still > longest ? still : longest; for (uint8_t s : l.age) { CHECK(s <= kLifeOldest); alive += s > 0; }
      seen[g % 100] = alive;                            // a stuck world has the same few numbers of cells again and again
      if (still >= 100) { int kinds = 0; for (int i = 0; i < 100; i++) { bool fresh = true; for (int k = 0; k < i; k++) fresh &= seen[k] != seen[i]; kinds += fresh; } CHECK(kinds >= 15); fewest = kinds < fewest ? kinds : fewest; }
      cells += alive; empty += alive < 50; bare = alive < 50 ? bare + 1 : 0; barest = bare > barest ? bare : barest; most = alive > most ? alive : most; if (still == 0) CHECK(alive > 5);
      if (g % 100 == 0) for (int y = 0; y < kLifeW; y++) { for (uint16_t& p : line) p = 0xABCD; lifeLine(l, y, line); for (int x = kLifeW; x < kLifeW + 8; x++) CHECK(line[x] == 0xABCD); }
    }
    lifeColours(l, 0); for (int y = 0; y < kLifeW; y++) { lifeLine(l, y, line); for (int x = 0; x < kLifeW; x++) CHECK(line[x] == 0); }
  }
  CHECK(groups > 100); CHECK(empty * 100 < steps * 8 && barest < 60);      // the screen is seldom nearly empty, and not for long
  printf("life: under 50 cells in %.1f%% of the steps, at most %d in a row\n", 100.0 * empty / steps, barest);
  printf("life: %s, %ld checks, %ld cells on average, at most %d, a new group every %ld steps, at the latest after %d, at least %d different sizes in 100 steps\n", bad ? "FAILED" : "all passed", checks, cells / steps, most, steps / (groups ? groups : 1), longest, fewest); return bad != 0;
}
