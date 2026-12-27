#include "unpack.h"
#include "scene.h"

namespace {
struct Unpacker {
  const uint8_t* in; int left; uint8_t* B; int want; uint32_t bits = 0; int have = 0, out = 0; bool bad = false;
  struct Codes { uint16_t count[16]; uint16_t* symbols; };
  int take(int n) {
    while (have < n) { if (left-- <= 0) { bad = true; return 0; } bits |= (uint32_t)FLASH_BYTE(in) << have; in++; have += 8; }
    const int v = bits & ((1u << n) - 1); bits >>= n; have -= n; return v;
  }
  void build(Codes& c, const uint8_t* lengths, int n) {
    uint16_t at[16]; for (uint16_t& k : c.count) k = 0;
    for (int i = 0; i < n; i++) c.count[lengths[i]]++;
    c.count[0] = 0; at[1] = 0; for (int i = 1; i < 15; i++) at[i + 1] = at[i] + c.count[i];
    for (int i = 0; i < n; i++) if (lengths[i]) c.symbols[at[lengths[i]]++] = i;
  }
  int symbol(const Codes& c) {
    int code = 0, first = 0, index = 0;
    for (int length = 1; length < 16; length++) {
      code |= take(1); const int n = c.count[length]; if (code - n < first) return c.symbols[index + code - first];
      index += n; first = (first + n) << 1; code <<= 1; if (bad) break;
    }
    bad = true; return 256;
  }
  bool run() {
    static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    for (bool last = false; !last && !bad;) {
      last = take(1); if (take(2) != 2) return false;                 // the generator only makes this kind
      const int literals = take(5) + 257, distances = take(5) + 1, codes = take(4) + 4; if (literals > 286 || distances > 30) return false;
      uint8_t lengths[320] = {}; uint16_t symbols[288], far[30]; Codes a, b; a.symbols = symbols; b.symbols = far;
      for (int i = 0; i < codes; i++) lengths[order[i]] = take(3);
      build(a, lengths, 19); for (int i = 0; i < 19; i++) lengths[i] = 0;
      for (int i = 0; i < literals + distances && !bad;) {
        int s = symbol(a), again = 1; if (s >= 16) { again = s == 16 ? 3 + take(2) : s == 17 ? 3 + take(3) : 11 + take(7); s = s == 16 && i ? lengths[i - 1] : 0; }
        if (i + again > literals + distances) return false;
        while (again--) lengths[i++] = s;
      }
      if (bad) return false;
      build(b, lengths + literals, distances); build(a, lengths, literals);
      for (int s; (s = symbol(a)) != 256 && !bad;) {
        if (s < 256) { if (out >= want) return false; B[out++] = s; continue; }
        s -= 257; if (s > 28) return false;
        const int more = s < 8 || s == 28 ? 0 : (s >> 2) - 1; int length = s == 28 ? 258 : s < 8 ? 3 + s : 3 + ((4 + (s & 3)) << more) + take(more);
        const int d = symbol(b); if (d > 29) return false;
        const int wide = d < 4 ? 0 : (d >> 1) - 1, back = d < 4 ? 1 + d : 1 + ((2 + (d & 1)) << wide) + take(wide); if (back > out || out + length > want) return false;
        while (length--) { B[out] = B[out - back]; out++; }
      }
    }
    return !bad && out == want;
  }
};
}  // namespace

bool unpack(const uint8_t* packed, int size, uint8_t* out, int bytes) { Unpacker u{packed, size, out, bytes}; return u.run(); }
