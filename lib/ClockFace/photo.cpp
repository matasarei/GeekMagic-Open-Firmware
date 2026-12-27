#include "photo.h"

namespace {
const uint8_t kOrder[64] = {0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};

inline int limit(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
int byte(Photo& p) {
  if (p.at == p.have) { p.have = p.bad ? 0 : p.read(p.from, p.in, sizeof p.in); p.at = 0; if (p.have <= 0) { p.have = 0; p.bad = true; return 0; } }
  return p.in[p.at++];
}
int word(Photo& p) { const int high = byte(p); return high << 8 | byte(p); }
int take(Photo& p, int n) {                      // the next n bits, at most 16
  while (p.count < n) {
    int b = byte(p); if (b == 0xFF && byte(p)) { p.bad = true; return 0; }      // a mark inside the picture: it is cut off
    p.bits = p.bits << 8 | b; p.count += 8;
  }
  p.count -= n; return p.bits >> p.count & ((1u << n) - 1);
}
int symbol(Photo& p, const Photo::Codes& c) {
  int code = 0, first = 0, index = 0;
  for (int length = 1; length <= 16; length++) {
    code |= take(p, 1); const int n = c.count[length]; if (code - first < n) return c.symbols[index + code - first];
    index += n; first = (first + n) << 1; code <<= 1; if (p.bad) break;
  }
  p.bad = true; return 0;
}
int number(Photo& p, int size) { if (!size) return 0; const int v = take(p, size); return v >> (size - 1) ? v : v - (1 << size) + 1; }

// One row or column of the inverse cosine transform. The factors are cosines * 2048.
template <int kStep, int kShift> void wave(const int* s, int* out) {
  const int e0 = (s[0] + s[4 * kStep]) * 1448, e1 = (s[0] - s[4 * kStep]) * 1448, e2 = s[2 * kStep] * 1892 + s[6 * kStep] * 784, e3 = s[2 * kStep] * 784 - s[6 * kStep] * 1892;
  const int a[4] = {e0 + e2, e1 + e3, e1 - e3, e0 - e2}, p = s[kStep], q = s[3 * kStep], r = s[5 * kStep], t = s[7 * kStep];
  const int o[4] = {p * 2009 + q * 1703 + r * 1138 + t * 400, p * 1703 - q * 400 - r * 2009 - t * 1138, p * 1138 - q * 2009 + r * 400 + t * 1703, p * 400 - q * 1138 + r * 1703 - t * 2009};
  for (int i = 0; i < 4; i++) { out[i * kStep] = (a[i] + o[i] + (1 << (kShift - 1))) >> kShift; out[(7 - i) * kStep] = (a[i] - o[i] + (1 << (kShift - 1))) >> kShift; }
}
void square(Photo& p, int part, uint8_t* out) {      // reads and unpacks 8 x 8 values
  const int kind = part ? 1 : 0; const uint8_t* quant = p.quant[p.use[part]]; int v[64] = {}; bool flat = true;
  p.before[part] += number(p, symbol(p, p.codes[kind]) & 15); v[0] = limit(p.before[part], -2048, 2047) * quant[0];
  for (int i = 1; i < 64 && !p.bad; i++) {
    const int s = symbol(p, p.codes[2 + kind]), size = s & 15; if (!size) { if (s != 0xF0) break; i += 15; continue; }
    i += s >> 4; if (i > 63) { p.bad = true; break; }
    v[kOrder[i]] = limit(number(p, size) * quant[i], -16384, 16383); flat = false;
  }
  if (flat) { const int c = limit((v[0] >> 3) + 128, 0, 255); for (int i = 0; i < 64; i++) out[i] = c; return; }
  for (int i = 0; i < 8; i++) { if (v[8 + i] | v[16 + i] | v[24 + i] | v[32 + i] | v[40 + i] | v[48 + i] | v[56 + i]) wave<8, 9>(v + i, v + i); else for (int k = 0, d = (v[i] * 1448 + 256) >> 9; k < 64; k += 8) v[k + i] = d; }
  for (int i = 0; i < 64; i += 8) { wave<1, 15>(v + i, v + i); for (int k = 0; k < 8; k++) out[i + k] = limit(v[i + k] + 128, 0, 255); }
}
}  // namespace

bool photoOpen(Photo& p, int (*read)(void*, uint8_t*, int), void* from) {
  p.read = read; p.from = from; p.have = p.at = p.count = p.y = p.every = 0; p.bits = 0; p.bad = false; p.wide = 0; int seen = 0;
  for (int& b : p.before) b = 0;
  if (word(p) != 0xFFD8) return false;
  while (!p.bad) {
    const int mark = word(p); int left = word(p) - 2; if (mark < 0xFFC0 || left < 0) return false;
    if (mark == 0xFFDB) {
      while (left >= 65 && !p.bad) { const int t = byte(p); if (t > 1) return false; for (uint8_t& q : p.quant[t]) q = byte(p); left -= 65; seen |= 1 << t; }
    } else if (mark == 0xFFC4) {
      while (left >= 17 && !p.bad) {
        const int t = byte(p); if (t & 0xEE) return false;
        Photo::Codes& c = p.codes[(t >> 4) * 2 + (t & 1)]; int n = 0; c.count[0] = 0; for (int i = 1; i <= 16; i++) n += c.count[i] = byte(p);
        if (n > 162 || n > left - 17) return false;
        for (int i = 0; i < 162; i++) c.symbols[i] = i < n ? byte(p) : 0;
        left -= 17 + n; seen |= 4 << ((t >> 4) * 2 + (t & 1));
      }
    } else if (mark == 0xFFC0) {
      if (left != 15 || byte(p) != 8 || word(p) != kPhotoW || word(p) != kPhotoW || byte(p) != 3) return false;
      for (int i = 0; i < 3; i++) { byte(p); const int s = byte(p); p.use[i] = byte(p); if (p.use[i] > 1) return false; if (!i) { p.wide = s >> 4; p.high = s & 15; } else if (s != 0x11) return false; }
      if (p.wide < 1 || p.wide > 2 || p.high < 1 || p.high > 2) return false;
      left = 0;
    } else if (mark == 0xFFDA) {
      if (left != 10 || byte(p) != 3) return false;
      for (int i = 0; i < 3; i++) { byte(p); if (byte(p) != (i ? 0x11 : 0)) return false; }
      byte(p); byte(p); byte(p); const int needed = 0x3D | (p.use[0] | p.use[1] | p.use[2] ? 2 : 0);
      return !p.bad && p.wide && (seen & needed) == needed;
    } else if (mark == 0xFFDD) {
      if (left != 2) return false;
      p.every = p.left = word(p); left = 0;
    } else if (mark >= 0xFFC1 && mark <= 0xFFCF) return false;      // progressive and other kinds
    while (left-- > 0 && !p.bad) byte(p);
  }
  return false;
}

int photoBand(Photo& p, uint8_t level) {
  if (p.y >= kPhotoW || p.bad) return 0;
  static const uint8_t mixed[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};      // sixteenths, for fine steps when it is dark
  const int w = p.wide * 8, h = p.high * 8;
  for (int left = 0; left < kPhotoW; left += w) {
    if (p.every && !p.left--) {
      p.left = p.every - 1; p.count = 0; for (int& b : p.before) b = 0;
      if ((word(p) & 0xFFF8) != 0xFFD0) { p.bad = true; return 0; }
    }
    for (int i = 0; i < p.wide * p.high; i++) square(p, 0, p.pixels[i]);
    square(p, 1, p.pixels[4]); square(p, 2, p.pixels[5]); if (p.bad) return 0;
    for (int y = 0; y < h; y++) {
      uint16_t* out = p.band + y * kPhotoW + left; const uint8_t* dots = mixed + (y & 3) * 4;
      for (int x = 0; x < w; x++) {
        const int light = p.pixels[(y >> 3) * p.wide + (x >> 3)][(y & 7) * 8 + (x & 7)], c = (y >> (p.high - 1)) * 8 + (x >> (p.wide - 1)), cb = p.pixels[4][c] - 128, cr = p.pixels[5][c] - 128;
        // 3 less, because JPEG leaves specks in black places, and black is see-through on the crystal
        const int r = limit(light - 3 + (cr * 359 >> 8), 0, 252) * level, g = limit(light - 3 - ((cb * 88 + cr * 183) >> 8), 0, 252) * level, b = limit(light - 3 + (cb * 454 >> 8), 0, 252) * level, m = dots[x & 3];
        const int five = m * 127, six = m * 63;      // 255 * 8 and 255 * 4 are one step
        *out++ = (uint16_t)(limit((r + five) >> 11, 0, 31) << 11 | limit((g + six) >> 10, 0, 63) << 5 | limit((b + five) >> 11, 0, 31));
      }
    }
  }
  p.y += h; return h;
}
