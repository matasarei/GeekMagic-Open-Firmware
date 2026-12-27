#include "matrix.h"
#include "matrix_font.h"
#include "unpack.h"

static_assert(kMatrixGlyphs * kSignPixels / 4 == kMatrixSignBytes, "matrix.h must know the number of signs");

namespace {
const int kCells = kMatrixCols * kMatrixRows, kHead = 15, kUnknown = 255, kDrops = 2;

struct Drop { int32_t pos; uint16_t speed; uint8_t tail; };   // pos in 1/256 rows, speed in 1/256 rows per second
Drop drops[kMatrixCols][kDrops];
uint8_t glyphs[kCells], wanted[kCells], drawn[kCells];
uint32_t noise = 1;

uint32_t rnd(uint32_t n) { noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5; return noise % n; }
uint8_t newGlyph(uint8_t old) { uint8_t g = rnd(kMatrixGlyphs - 1); return g >= old ? g + 1 : g; }
void start(Drop& d, int above) {
  d.tail = kMatrixRows / 2 + rnd(kMatrixRows); d.speed = kMatrixRows * 256 * (40 + rnd(63)) / 100;   // 1 to 2.5 seconds per screen
  d.pos = -256 * (int32_t)(above + rnd(kMatrixRows));
}
}  // namespace

void matrixRedraw() { for (uint8_t& d : drawn) d = kUnknown; }
void matrixReset(uint32_t seed) {
  noise = seed | 1;
  for (uint8_t& c : glyphs) c = rnd(kMatrixGlyphs);
  for (uint8_t& w : wanted) w = 0;
  for (int c = 0; c < kMatrixCols; c++) for (int k = 0; k < kDrops; k++) start(drops[c][k], k * kMatrixRows);
  matrixRedraw();
}
void matrixStep(uint32_t ms) {
  if (ms > 200) ms = 200;                              // after a pause go on calmly
  for (int c = 0; c < kMatrixCols; c++) {
    uint8_t light[kMatrixRows] = {};
    for (Drop& d : drops[c]) {
      int before = d.pos >> 8;
      d.pos += (int32_t)(d.speed * ms / 1000);
      int head = d.pos >> 8;
      for (int r = before + 1; r <= head; r++) if (r >= 0 && r < kMatrixRows) { uint8_t& s = glyphs[r * kMatrixCols + c]; s = newGlyph(s); drawn[r * kMatrixCols + c] = kUnknown; }
      for (int r = 0; r < kMatrixRows; r++) {
        int behind = head - r, v = behind < 0 || behind > d.tail ? 0 : !behind ? kHead : 1 + 12 * (d.tail - behind) * (d.tail + d.tail / 2 - behind / 2) / (d.tail * d.tail + d.tail * d.tail / 2);
        if (v > light[r]) light[r] = v;
      }
      if (head - d.tail > kMatrixRows) start(d, 1);
    }
    for (int r = 0; r < kMatrixRows; r++) {
      int i = r * kMatrixCols + c; wanted[i] = light[r];
      if (light[r] && rnd(4000) < ms) { glyphs[i] = newGlyph(glyphs[i]); drawn[i] = kUnknown; }   // now and then a sign changes
    }
  }
}
int matrixNext(int from) {
  for (int i = from; i < kCells; i++) if (drawn[i] != wanted[i]) return i;
  return -1;
}
bool matrixSigns(uint8_t* signs) { return unpack(kMatrixSigns, sizeof kMatrixSigns, signs, kMatrixSignBytes); }
void matrixDraw(const uint8_t* signs, int cell, uint8_t level, uint16_t* out) {
  int v = wanted[cell]; uint16_t colour[4] = {0, 0, 0, 0};
  int red = v == kHead ? 205 : v * v / 3, green = v == kHead ? 255 : 30 + v * 15, blue = v == kHead ? 215 : 8 + v * 5;
  if (v) for (int a = 1; a < 4; a++) {
    int m = level * a; colour[a] = (uint16_t)((red * m / 765) >> 3 << 11 | (green * m / 765) >> 2 << 5 | (blue * m / 765) >> 3);
  }
  const uint8_t* p = signs + glyphs[cell] * (kSignPixels / 4);
  for (int i = 0; i < kSignPixels; i += 4) { uint8_t b = *p++; for (int k = 0; k < 4; k++) *out++ = colour[b >> (k * 2) & 3]; }
  drawn[cell] = wanted[cell];
}
