// Runs Matrix rain for ten simulated minutes per seed and checks bounds, coverage, fading and dimming.
#include "../../lib/ClockFace/matrix.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
int main() {
  static uint16_t out[kSignPixels + 16]; static uint8_t signs[kMatrixSignBytes + 16]; memset(signs, 0xAB, sizeof signs);
  CHECK(matrixSigns(signs)); for (int k = 0; k < 16; k++) CHECK(signs[kMatrixSignBytes + k] == 0xAB);
  for (uint32_t seed : {0u, 1u, 77u, 4294967295u}) {
    matrixReset(seed); const int n = kMatrixCols * kMatrixRows; int first = 0, busiest = 0; long lit = 0, total = 0; static bool seen[kMatrixCols * kMatrixRows]; memset(seen, 0, sizeof seen);
    CHECK(kMatrixCols * kSignW == 240 && kMatrixRows * kSignH == 240);
    for (int i = matrixNext(0); i >= 0; i = matrixNext(i + 1)) { matrixDraw(signs, i, 255, out); first++; }
    CHECK(first == n); CHECK(matrixNext(0) == -1);
    for (int f = 0; f < 12000; f++) {
      matrixStep(f % 500 == 499 ? 60000 : 50); int now = 0, last = -1;
      for (int i = matrixNext(0); i >= 0; i = matrixNext(i + 1)) {
        CHECK(i > last && i < n); last = i; for (uint16_t& p : out) p = 0xABCD;
        matrixDraw(signs, i, 255, out); now++; bool any = false;
        for (int k = 0; k < kSignPixels; k++) any |= out[k] != 0;
        for (int k = kSignPixels; k < kSignPixels + 16; k++) CHECK(out[k] == 0xABCD);
        seen[i] |= any; lit += any; total++;
      }
      if (now > busiest) busiest = now;
    }
    int never = 0; for (int i = 0; i < n; i++) never += !seen[i];
    CHECK(never == 0); CHECK(lit > 1000 && lit < total);
    matrixRedraw(); for (int i = matrixNext(0); i >= 0; i = matrixNext(i + 1)) { matrixDraw(signs, i, 0, out); for (int k = 0; k < kSignPixels; k++) CHECK(out[k] == 0); }
    if (seed == 1) printf("busiest frame %d%% of the screen\n", busiest * 100 / n);
  }
  printf("%s, %ld checks\n", bad ? "FAILED" : "matrix: all passed", checks); return bad != 0;
}
