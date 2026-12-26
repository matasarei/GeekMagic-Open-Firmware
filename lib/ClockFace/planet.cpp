#include "planet.h"
#include "feed.h"
#ifdef __xtensa__
#pragma GCC optimize("O2")                       // the globe needs every bit of speed
#endif
#include "earth_map.h"

namespace {
const int kSea = 132, kTurnMs = 75000, kAir = (kPlanetR + 8) * (kPlanetR + 8), kPart = 65536 / kPlanetR;
int clamp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
uint16_t rgb(int r, int g, int b, int level) { level++; return (uint16_t)((clamp(r) * level >> 8) >> 3 << 11 | (clamp(g) * level >> 8) >> 2 << 5 | (clamp(b) * level >> 8) >> 3); }
uint32_t hash(uint32_t v) { v *= 2654435761u; v ^= v >> 15; v *= 2246822519u; return v ^ v >> 13; }
int root(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
float sine(float turns) {                         // good to 0.002, so the maths library is not needed
  turns -= (int)turns; if (turns < 0) turns += 1;
  float s = turns < 0.5f ? 1 : -1, x = turns < 0.5f ? turns : turns - 0.5f, q = x * (0.5f - x);
  return s * 16 * q / (1.25f - 4 * q);
}
struct Area { int16_t lon, lat; uint8_t wide, high, strength; };      // an oval, degrees
const Area kDry[] = {{8, 23, 32, 11, 90}, {46, 23, 11, 10, 90}, {62, 36, 17, 10, 70}, {97, 42, 18, 7, 75}, {131, -25, 15, 9, 85}, {20, -24, 7, 7, 65}, {-111, 34, 8, 8, 65}, {-69, -32, 5, 18, 55}};
const Area kCrowded[] = {{14, 49, 24, 10, 50}, {-82, 37, 15, 10, 50}, {-120, 37, 6, 9, 35}, {79, 22, 11, 13, 55}, {114, 32, 11, 12, 55}, {138, 36, 8, 7, 80}, {108, -5, 15, 9, 35},
  {31, 28, 4, 5, 90}, {5, 8, 12, 5, 25}, {28, -27, 6, 6, 40}, {-46, -21, 9, 9, 45}, {-60, -34, 6, 5, 40}, {-100, 20, 8, 6, 45}, {42, 54, 16, 7, 28}, {48, 32, 10, 8, 30}, {148, -35, 6, 5, 40}};
template <int N> int within(const Area (&areas)[N], int lon, int lat) {   // greatest strength at this place
  int most = 0;
  for (const Area& a : areas) {
    int x = (lon - a.lon) * 256 / a.wide, y = (lat - a.lat) * 256 / a.high; if (x > 256 || x < -256 || y > 256 || y < -256) continue;
    int in = 65536 - x * x - y * y; in = in < 0 ? 0 : in >> 8; if (in * a.strength >> 8 > most) most = in * a.strength >> 8;
  }
  return most;
}
int patch(int x, int y, int cells, uint32_t seed) {   // smooth noise 0..255 that closes around the planet
  int step = kMapW / cells, ix = x / step, iy = y / step, fx = x % step * 256 / step, fy = y % step * 256 / step;
  fx = fx * fx * (768 - 2 * fx) >> 16; fy = fy * fy * (768 - 2 * fy) >> 16;
  int v[4]; for (int i = 0; i < 4; i++) v[i] = hash(seed + (ix + (i & 1)) % cells + (iy + (i >> 1)) * 131 + cells * 7919) & 255;
  return ((v[0] * (256 - fx) + v[1] * fx) * (256 - fy) + (v[2] * (256 - fx) + v[3] * fx) * fy) >> 16;
}
// lon 1024 per turn, lat 0..511 from north to south, smoothed between the points of a map with 2^B units per point
template <int B> inline int look(const uint8_t* map, int lon, int lat) {
  const int width = 1024 >> B, height = 512 >> B, size = 1 << B;
  int x = lon >> B & (width - 1), y = lat >> B, fx = lon & (size - 1), fy = lat & (size - 1), n = (x + 1) & (width - 1);
  const uint8_t *a = map + y * width, *b = y < height - 1 ? a + width : a;
  int top = (a[x] << B) + (a[n] - a[x]) * fx, low = (b[x] << B) + (b[n] - b[x]) * fx;
  return ((top << B) + (low - top) * fy) >> (2 * B);
}
struct Place { int lon, lat; };
inline Place place(const Planet& p, int x, int y) {            // what is seen at this pixel; the axis leans by 23.4 degrees
  const int u = x * 235 + y * 102, v = y * 235 - x * 102;      // 1/256 pixels
  int sv = (v < 0 ? -v : v) * kPart >> 16, su = (u < 0 ? -u : u) * kPart >> 10; if (sv > 255) sv = 255;
  int lat = p.angle[sv], lon = (int)((uint32_t)su * p.widen[sv] >> 20); lon = p.angle[lon > 255 ? 255 : lon];
  return {u < 0 ? -lon : lon, v < 0 ? 255 - lat : 256 + lat};
}
}  // namespace

bool earthLand(int lon, int lat) {
  const int x = lon >> 3 & 127, y = lat >> 3 & 63, n = (x + 1) & 127, m = y < 63 ? y + 1 : y, fx = lon & 7, fy = lat & 7;
  const auto at = [](int x, int y) { const int i = y * kMapW + x; return FLASH_BYTE(kEarth + i / 2) >> (i & 1) * 4 & 15; };
  return (at(x, y) * (8 - fx) + at(n, y) * fx) * (8 - fy) + (at(x, m) * (8 - fx) + at(n, m) * fx) * fy >= 480;
}

int planetSun(int day, int minute, float lat, float lon, bool& morning) {
  float year = (day - 81) / 365.0f, tilt = 0.398f * sine(year), tiltCos = 1 - tilt * tilt / 2 - tilt * tilt * tilt * tilt / 8;
  float late = 9.87f * sine(2 * year) - 7.53f * sine(year + 0.25f) - 1.5f * sine(year);      // sundials and clocks differ, minutes
  float hour = (minute + lon * 4 + late - 720) / 1440; hour -= (int)hour; if (hour > 0.5f) hour -= 1; if (hour < -0.5f) hour += 1;
  float a = sine(lat / 360) * tilt, b = sine(lat / 360 + 0.25f) * tiltCos, height = a + b * sine(hour + 0.25f) + 0.0145f, noon = a + b + 0.0145f;
  morning = hour < 0;
  if (height >= 0) return noon < 0.02f ? 0 : (int)(256 * height / noon);
  return height < -0.2f ? -256 : (int)(1280 * height);              // dark about an hour after sunset
}

void planetReset(Planet& p, uint32_t seed, float lon) {
  seed = hash(seed); p.spin = 0; p.start = (int)((lon + 180) * 1024 / 360) & 1023; p.sunX = 0; p.sunZ = 256; p.level = 255;
  for (int i = 0; i < kMapH * kMapW; i++) {
    const int x = i % kMapW, y = i / kMapW, east = (x * 45 >> 4) - 179, north = 89 - (y * 45 >> 4), rough = patch(x, y, 32, 5) >> 4;
    const int land = FLASH_BYTE(kEarth + i / 2) >> (i & 1) * 4 & 15; const bool ice = north > 59 && east > -58 && east < -18;     // Greenland
    p.map[i] = land < 8 ? 62 + land * 9 + rough : 135 + (land - 8) + rough + (ice ? 85 : within(kDry, east, north) * (160 + rough * 6) >> 8);
    const bool town = land > 4 && !ice && north < 66 && north > -56 && (int)(hash(i + 77) % 100) < 4 + within(kCrowded, east, north);
    if (!(i & 7)) p.towns[i >> 3] = 0;
    p.towns[i >> 3] |= town << (i & 7);
  }
  for (int i = 0, n = 0; n < kStars; i++) {                       // only in the corners, the globe covers the rest
    const uint32_t h = hash(i + 900); const int x = 2 + h % 236, y = 2 + (h >> 10) % 236, dx = x - 120, dy = y - 120;
    if (dx * dx + dy * dy > 125 * 125 && (dx > 0) == (n & 1) && (dy > 0) == (n >> 1 & 1)) { p.starX[n] = x; p.starY[n++] = y; }
  }
  for (int i = 0; i < kMapH * kMapW / 4; i++) {
    const int x = i % (kMapW / 2) * 2, y = i / (kMapW / 2) * 2;
    p.clouds[i] = clamp((patch(x, y, 8, seed) * 7 + patch(x, y, 16, seed) * 6 + patch(x, y, 32, seed) * 5) / 18 * 3 / 2 - 64);
  }
  for (int i = 0; i < 256; i++) {
    int d = kSea - i, u = i - kSea; uint8_t* c = p.colours[i];
    if (d > 0) { c[0] = clamp(24 - d / 3); c[1] = clamp(118 - d); c[2] = clamp(210 - d * 4 / 5); }
    else { c[0] = clamp(44 + u * 2); c[1] = clamp(124 + u * 2 / 3); c[2] = clamp(44 + u * 2 / 3); }
   
  }
  for (int a = 0, s = 0; a < 256; a++) for (int to = (int)(sine((a + 1) / 1024.0f) * 256); s <= to && s < 256; s++) p.angle[s] = a;
  p.angle[255] = 255;
  for (int i = 0; i <= 1024; i++) p.depth[i] = clamp(root(i * 64));       // quarter pixels: sqrt(4 i) * 4
  for (int i = 0; i <= 256; i++) { int w = root((65536 - i * i) * 4); p.widen[i] = w < 129 ? 65535 : 65536 * 128 / w; }   // 1 / width of the circle of latitude
}

void planetStep(Planet& p, uint32_t ms, int sun, bool morning, uint8_t level) {
  p.spin = (p.spin + (ms > 200 ? 200 : ms)) % (kTurnMs * 8);
  int side = root(65536 - sun * sun); p.sunZ = sun; p.sunX = morning ? side : -side; p.level = level;
  p.turn = (p.start + 1024 * 9 - p.spin * 1024 / kTurnMs) & 1023;      // to the east, as seen with north on top
  p.drift = p.spin * 128 / kTurnMs & 1023;
}

void planetLine(const Planet& p, int line, uint16_t* out) {
  const int y = line - kPlanetW / 2, yy = y * y, up = p.sunZ > -200 ? -50 : 0, globe = kPlanetR * kPlanetR, turn = p.turn;
  for (int i = 0; i < kPlanetW; i++) out[i] = 0;
  const int half = yy < globe ? root(globe - yy - 1) : -1, rim = root(kAir - yy - 1 > 0 ? kAir - yy - 1 : 0);
  uint16_t* mid = out + kPlanetW / 2;
  if (yy < kAir) for (int x = half + 1; x <= rim && x < 120; x++) for (int side = -1; side < 2; side += 2) {      // thin air around the globe
    int day = (x * side * p.sunX + y * up) * kPart >> 16; day = (day * 3 >> 2) + (p.sunZ > 0 ? p.sunZ >> 1 : 0); day = day < 0 ? 0 : day > 200 ? 200 : day;
    const int gap = kAir - x * x - yy, k = gap * gap >> 14, glow = k * (60 + (day * 7 >> 3)) >> 8; mid[x * side] = rgb(glow * 60 >> 8, glow * 130 >> 8, glow, p.level);
  }
  Place next = place(p, -half, y);
  for (int x = -half; x <= half; x += 2) {              // two pixels share the light and the clouds
    if (!(x & 6)) feedScreen();
    const Place here = next; next = place(p, x + 2 > half ? half : x + 2, y);
    const int z = p.depth[(globe - x * x - yy) * (1024 * 1024 / globe) >> 10];
    int cloud = (look<4>(p.clouds, here.lon + turn + p.drift, here.lat) - 140) * 5; cloud = cloud < 0 ? 0 : cloud > 190 ? 190 : cloud;
    int day = (((x * p.sunX + y * up) * (kPart >> 2) >> 6) + z * p.sunZ) >> 8; day = (day + 22) * 5 >> 2; day = day < 0 ? 0 : day > 256 ? 256 : day;
    const int lr = 15 + (day * 241 >> 8), lg = 22 + (day * 234 >> 8), lb = 39 + (day * 217 >> 8);                 // from a hint of moonlight to sunlight
    const int edge = 255 - z, air = edge * edge * edge >> 16, glow = air * (72 + (day * 5 >> 3)) >> 8, gr = glow * 60 >> 8, gg = glow * 130 >> 8;
    const int dusk = day < 90 ? ((90 - day) * 3 > 256 ? 256 : (90 - day) * 3) * (256 - (cloud >> 1)) >> 8 : 0;
    for (int i = 0; i < 2 && x + i <= half; i++) {
      const int lon = (i ? (here.lon + next.lon) >> 1 : here.lon) + turn, lat = i ? (here.lat + next.lat) >> 1 : here.lat;
      const int land = look<3>(p.map, lon, lat), cold = lat < 256 ? 255 - lat : lat - 256;
      const uint8_t* c = p.colours[land]; int r = c[0], g = c[1], b = c[2];
      if (cold * 2 + land > 545) { r = 225; g = 235; b = 245; }
      if (cloud) { r += (245 - r) * cloud >> 8; g += (248 - g) * cloud >> 8; b += (252 - b) * cloud >> 8; }
      r = (r * lr >> 8) + gr; g = (g * lg >> 8) + gg; b = (b * lb >> 8) + glow;
      if (dusk) {
        const int at = (lat >> 3) * kMapW + (lon >> 3 & 127);
        if (p.towns[at >> 3] >> (at & 7) & 1) {          // a bright middle and a warm edge
          const int ox = (lon & 7) * 2 - 7, oy = (lat & 7) * 2 - 7, dot = 62 - ox * ox - oy * oy;
          if (dot > 0) { const int k = (dot > 32 ? 256 : dot * 8) * dusk >> 8; r += (270 - r) * k >> 8; g += (205 - g) * k >> 8; b += ((dot > 40 ? 130 : 50) - b) * k >> 8; }
        }
      }
      mid[x + i] = rgb(r, g, b, p.level);
    }
  }
  for (int i = 0; i < kStars; i++) {
    const int off = line - p.starY[i]; if (off < -1 || off > 1) continue;
    const int wave = (int)((p.spin >> 3) + i * 97) & 255, k = 255 - (wave < 128 ? wave : 255 - wave) * 3 / 4; uint16_t* at = out + p.starX[i];
    const uint16_t bright = rgb(k, k, k, p.level), soft = rgb(k / 2, k / 2, k * 5 / 8, p.level);
    if (off) *at = soft; else { *at = bright; at[-1] = at[1] = soft; }
    if (i % 4 == 0 && off >= 0) at[0] = at[1] = bright;     // some are bigger
  }
}
