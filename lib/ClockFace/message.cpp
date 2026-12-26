#include "message.h"
#include <math.h>
#include "scene.h"
#include "font/glcdfont.h"                 // the 5 x 7 letters of the display library

namespace {
const int kPitch = 27, kGap = 12, kScale = 3, kSignH = 96, kSignSpace = 12, kWidest = 236;

uint8_t column(char c, int i) { return i < 0 || i > 4 ? 0 : FLASH_BYTE(font + (uint8_t)c * 5 + i); }
int first(char c) { int i = 0; while (i < 4 && !column(c, i)) i++; return i; }
int columns(char c) {                                               // with the gap; narrow letters take less room
  if (c == ' ') return 4;
  int last = 4; while (last > 0 && !column(c, last)) last--;
  return last - first(c) + 2;
}
uint16_t rgb(int r, int g, int b) { return (uint16_t)(r >> 3 << 11 | g >> 2 << 5 | b >> 3); }

float toEdge(float x, float y, float ax, float ay, float bx, float by) {      // distance to the line from a to b
  const float ex = bx - ax, ey = by - ay, px = x - ax, py = y - ay; float t = (px * ex + py * ey) / (ex * ex + ey * ey); t = t < 0 ? 0 : t > 1 ? 1 : t;
  const float dx = px - ex * t, dy = py - ey * t; return sqrtf(dx * dx + dy * dy);
}
float cover(float d) { return d < -0.5f ? 0 : d > 0.5f ? 1 : d + 0.5f; }
float signAt(float x, float y) {                                    // 0..1: a triangle with round corners, without the "!"; x from the middle
  const float r = 9, top = 11, low = kSignH - 10, half = 45, side = (y - top) * half / (low - top); x = fabsf(x);
  float d = toEdge(x, y, 0, top, half, low); const float under = toEdge(x, y, -half, low, half, low); d = under < d ? under : d;
  const float shape = cover(r + (y >= top && y <= low && x <= side ? d : -d));
  const float bar = cover(5.5f - (y - 34) * 0.05f - toEdge(x, y, 0, 36, 0, 60)), dot = cover(6 - toEdge(x, y, 0, 76, 0, 76.1f));
  return shape * (1 - (bar > dot ? bar : dot));
}
}  // namespace

void messageLayout(Message& m, const char* p, bool warning, int top, int bottom) {
  m.count = 0; m.sign = warning; int y = warning ? kSignH + kSignSpace : 0; bool amber = false, start = true;
  while (*p && m.count < kMessageLines) {
    if (start) { amber = *p == kAmber; if (amber) p++; }
    if (start && *p == '\n') { y += kGap; p++; continue; }
    const char *end = p; int w = 0, scale = kScale;
    for (;; scale--) {
      const char* fit = nullptr; int fitW = 0; end = p; w = 0;         // the last space that still fits
      while (*end && *end != '\n' && w + columns(*end) * scale <= kWidest) { if (*end == ' ') { fit = end; fitW = w; } w += columns(*end) * scale; end++; }
      start = !*end || *end == '\n'; if (start) break;
      if (fit) { end = fit; w = fitW; break; }
      if (scale == 1) break;
    }
    m.lines[m.count++] = {p, (uint8_t)(end - p), (uint8_t)w, (uint8_t)scale, (int16_t)(y + (kScale - scale) * 4), amber}; y += kPitch;
    p = *end == ' ' || *end == '\n' ? end + 1 : end;
  }
  m.height = y; const int from = top + (bottom - top - y > 0 ? (bottom - top - y) / 2 : 0); m.signY = from;
  for (int i = 0; i < m.count; i++) m.lines[i].y += from;
}
void messageLine(const Message& m, int y, uint16_t* out) {
  for (int x = 0; x < kMessageW; x++) out[x] = 0;
  const int s = y - m.signY;
  if (m.sign && s >= 0 && s < kSignH) for (int x = -60; x < 60; x++) { const float k = signAt(x + 0.5f, s + 0.5f); out[kMessageW / 2 + x] = rgb(255 * k, 185 * k, 20 * k); }
  for (int i = 0; i < m.count; i++) {
    const Message::Line& l = m.lines[i]; const int row = y - l.y; if (row < 0 || row >= 8 * l.scale) continue;
    const uint16_t colour = l.amber ? rgb(255, 190, 40) : rgb(255, 255, 255); int x = (kMessageW - l.width + l.scale) / 2;
    for (int c = 0; c < l.length; c++) {
      const char letter = l.text[c]; const int n = columns(letter), from = letter == ' ' ? 0 : first(letter);
      for (int k = 0; k < n; k++, x += l.scale) {
        const bool lit = k < n - 1 && (column(letter, from + k) >> row / l.scale & 1);
        for (int j = 0; lit && j <= l.scale; j++) if (x + j >= 0 && x + j < kMessageW) out[x + j] = colour;
      }
    }
  }
}
