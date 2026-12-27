// Unpacks photos and compares them with another decoder; damaged and foreign files must never write outside or hang.
// Arguments: pairs of name.jpg and name.rgb (240 x 240 x 3 from Pillow). Files named bad* must be refused.
#include "../../lib/ClockFace/photo.h"
#include "../../lib/ClockFace/scene.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
static std::vector<uint8_t> load(const std::string& n) { std::vector<uint8_t> d; if (FILE* f = fopen(n.c_str(), "rb")) { int c; while ((c = fgetc(f)) != EOF) d.push_back(c); fclose(f); } return d; }
struct Source { const std::vector<uint8_t>* d; size_t at; };
static int get(void* s, uint8_t* to, int n) { Source& a = *(Source*)s; int k = 0; while (k < n && a.at < a.d->size()) to[k++] = (*a.d)[a.at++]; return k; }
static struct { uint8_t before[64]; Photo p; uint8_t after[64]; } M;
int main(int n, char** v) {
  CHECK(sizeof(Photo) <= (size_t)kBufBytes); double worst = 0; int photos = 0; uint32_t noise = 1;
  static uint16_t line[240];
  for (int i = 1; i < n; i++) {
    const std::string name = v[i]; const auto file = load(name + ".jpg"); CHECK(!file.empty()); memset(&M, 0xA5, sizeof M);
    Source s{&file, 0}; const bool ok = photoOpen(M.p, get, &s, 255), foreign = name.find("/bad") != std::string::npos; CHECK(ok == !foreign); if (!ok) continue;
    const auto want = load(name + ".rgb"); CHECK(want.size() == 240 * 240 * 3); if (want.size() != 172800) continue; double off = 0; int y = 0;
    for (int rows; (rows = photoBand(M.p)); y += rows) for (int k = 0; k < rows * 240; k++) {
      if (k % 240 == 0) photoLine(M.p, k / 240, line);
      const uint8_t* w = &want[(y * 240 + k) * 3]; const int c = line[k % 240], rgb[3] = {(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31};
      for (int j = 0; j < 3; j++) off += abs(rgb[j] - w[j]);
    }
    CHECK(y == 240); off /= 172800; CHECK(off < 6); if (off > worst) worst = off; photos++;
    s.at = 0; CHECK(photoOpen(M.p, get, &s, 0)); while (int rows = photoBand(M.p)) for (int k = 0; k < rows; k++) { photoLine(M.p, k, line); for (uint16_t c : line) CHECK(c == 0); }
    for (int t = 0; t < 400; t++) {                    // damaged: some bytes changed or the end missing
      auto broken = file; for (int k = 0; k < 1 + t % 5; k++) { noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5; broken[noise % (t & 1 ? 700 : broken.size())] = noise >> 9; }
      if (t % 4 == 0) broken.resize(noise % broken.size()); Source b{&broken, 0}; int total = 0;
      if (photoOpen(M.p, get, &b, 200)) while (int rows = photoBand(M.p)) { total += rows; for (int k = 0; k < rows; k++) photoLine(M.p, k, line); } CHECK(total <= 240);
    }
    for (int k = 0; k < 64; k++) CHECK(M.before[k] == 0xA5 && M.after[k] == 0xA5);
  }
  CHECK(photos > 3); printf("%s, %d photos, colours differ by %.1f of 255 at most on average, %zu bytes of memory, %ld checks\n", bad ? "FAILED" : "photo: all passed", photos, worst, sizeof(Photo), checks); return bad != 0;
}
