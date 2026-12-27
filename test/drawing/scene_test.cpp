#include "../../lib/ClockFace/scene.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
static int bad; 
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)
static State at(int y, int m, int d, int h, int mi) { State s{}; s.year=y; s.month=m; s.day=d; s.hour=h; s.minute=mi; s.level=255; s.isDay=true; return s; }
int main() {
  // Published full and new moons (UTC); allow 2 percent of a month, about 14 hours.
  auto near = [](int p, int want) { int d = (p - want + 1500) % 1000 - 500; return d > -21 && d < 21; };
  CHECK(near(moonPhase(at(2024,1,25,17,54)), 500)); CHECK(near(moonPhase(at(2024,4,8,18,21)), 0));
  CHECK(near(moonPhase(at(2025,3,14,6,55)), 500)); CHECK(near(moonPhase(at(2026,8,12,17,37)), 0));
  CHECK(activeHoliday(at(2026,12,19,12,1)) == HOLIDAY_OFF); { State t = at(2026,12,25,12,1); int tree = 0;
    for (t.ms = 0; t.ms < 160000; t.ms += 1000) tree += activeHoliday(t) == HOLIDAY_TREE;
    CHECK(tree == 120); t.ms = 59999; CHECK(activeHoliday(t) == HOLIDAY_TREE); t.ms = 60000; CHECK(activeHoliday(t) == HOLIDAY_OFF);
    t.ms = 79999; CHECK(activeHoliday(t) == HOLIDAY_OFF); t.ms = 80000; CHECK(activeHoliday(t) == HOLIDAY_TREE); }
   CHECK(activeHoliday(at(2026,12,31,23,55)) == HOLIDAY_FIREWORKS);
  CHECK(activeHoliday(at(2027,1,1,0,29)) == HOLIDAY_FIREWORKS); CHECK(activeHoliday(at(2027,1,7,12,1)) == HOLIDAY_OFF);
  // Easter against the published dates, always a Sunday; the days around it stay normal
  auto on = [](State s, Holiday h) { int n = 0; for (s.ms = 0; s.ms < 320000; s.ms += 1000) n += activeHoliday(s) == h; return n; };
  auto easter = [&](int y, int m, int d, int kind) { State s = at(y,m,d,12,1); s.easter = kind; const int other = on(s, HOLIDAY_FOOLS) + on(s, HOLIDAY_ROCKET); return on(s, HOLIDAY_EGGS) == (other ? 120 : 240) && (!other || other == 120); };      // 1 April 2029 is Easter too
  const int west[][3] = {{2024,3,31},{2025,4,20},{2026,4,5},{2027,3,28},{2028,4,16},{2029,4,1},{2030,4,21},{2038,4,25},{2008,3,23}}, east[][3] = {{2024,5,5},{2025,4,20},{2026,4,12},{2027,5,2},{2028,4,16},{2029,4,8},{2030,4,28},{2008,4,27}};
  for (auto& e : west) { CHECK(easter(e[0], e[1], e[2], 1)); CHECK(easter(e[0], e[1], e[2], 3)); }
  for (auto& e : east) { CHECK(easter(e[0], e[1], e[2], 2)); }
  CHECK(!easter(2027,3,28,2)); CHECK(!easter(2027,5,2,1)); CHECK(!easter(2027,3,29,3));
  for (int y = 2000; y < 2100; y++) for (int k = 0; k < 2; k++) { int d = easterDay(y, k); CHECK(d >= -9 && d <= 39); }
  // Church holidays only if they are wanted, by the calendars that are wanted; the tree is for New Year and stays
  { auto church = [&](int y, int m, int d, int kind, Holiday h) { State s = at(y,m,d,12,1); s.easter = kind; return on(s, h); };
    for (int kind = 0; kind < 4; kind++) { CHECK(church(2026,12,25,kind,HOLIDAY_BELLS) == (kind & 1 ? 120 : 0)); CHECK(church(2027,1,7,kind,HOLIDAY_BELLS) == (kind & 2 ? 240 : 0)); CHECK(church(2026,12,25,kind,HOLIDAY_TREE) == (kind & 1 ? 120 : 240)); CHECK(church(2026,12,6,kind,HOLIDAY_BOOT) == (kind ? 240 : 0)); }
    for (int d : {24, 26}) CHECK(church(2026,12,d,3,HOLIDAY_BELLS) == 0); for (int d : {6, 8}) CHECK(church(2027,1,d,3,HOLIDAY_BELLS) == 0);
    for (int m = 1; m <= 12; m++) for (int d = 1; d <= 30; d++) CHECK(!church(2027,m,d,0,HOLIDAY_EGGS) && !church(2027,m,d,0,HOLIDAY_BELLS) && !church(2027,m,d,0,HOLIDAY_BOOT)); }
  const int days[][3] = {{9,13,HOLIDAY_PROGRAMMER},{3,14,HOLIDAY_PI},{5,4,HOLIDAY_SABERS},{10,31,HOLIDAY_PUMPKIN},{2,14,HOLIDAY_HEARTS},{4,12,HOLIDAY_ROCKET},{3,8,HOLIDAY_FLOWERS},{4,1,HOLIDAY_FOOLS},{8,12,HOLIDAY_METEORS},{8,13,HOLIDAY_CAT},{4,22,HOLIDAY_GLOBE},{9,18,HOLIDAY_BEER},{2,6,HOLIDAY_DRAGON}};
  for (auto& d : days) { CHECK(on(at(2027,d[0],d[1],12,1), (Holiday)d[2]) == 240); if (d[1] > 1) CHECK(on(at(2027,d[0],d[1]-1,12,1), (Holiday)d[2]) == 0); }
  const int fest[][2] = {{2023,16},{2024,21},{2025,20},{2026,19}}, lunar[][3] = {{2026,2,17},{2028,1,26},{2029,2,13},{2033,1,31},{2034,2,19},{2060,2,2}};
  for (auto& f : fest) CHECK(on(at(f[0],9,f[1],12,1), HOLIDAY_BEER) == 240); for (int y = 2024; y < 2070; y++) { int n = 0, l = 0; for (int d = 1; d <= 30; d++) n += on(at(y,9,d,12,1), HOLIDAY_BEER) > 0; for (int d = 20; d <= 51; d++) l += on(at(y, d > 31 ? 2 : 1, d > 31 ? d - 31 : d, 12, 1), HOLIDAY_DRAGON) > 0; CHECK(n == 1); CHECK(l == (y >= 2026 && y <= 2060)); }
  for (auto& l : lunar) CHECK(on(at(l[0],l[1],l[2],12,1), HOLIDAY_DRAGON) == 240);
  { int cats = 0; for (int m = 1; m <= 12; m++) cats += on(at(2026,m,13,12,1), HOLIDAY_CAT) > 0; CHECK(cats == 3 && on(at(2026,2,13,12,1), HOLIDAY_CAT) && on(at(2026,3,13,12,1), HOLIDAY_CAT) && on(at(2026,11,13,12,1), HOLIDAY_CAT)); }
  { State f = at(2027,4,1,12,34); int n = 0; for (f.ms = 0; f.ms < 60000; f.ms += 1000) n += timeUpsideDown(f); CHECK(n == 6); f.holiday = HOLIDAY_OFF; f.ms = 55000; CHECK(!timeUpsideDown(f)); f = at(2027,4,2,12,34); f.ms = 55000; CHECK(!timeUpsideDown(f));
    static uint8_t up[kBufBytes], down[kBufBytes]; f = at(2027,4,1,12,34); f.ms = 48000; drawClock(f, up); f.ms = 55000; drawClock(f, down);      // only the time turns, and it turns by exactly half a circle
    const auto pixel = [](const uint8_t* b, int x, int y) { const uint8_t v = b[(y * kW + x) / 2]; return x & 1 ? v >> 4 : v & 15; }; for (int y = 0; y < kZoneH; y++) for (int x = 0; x < kW; x++) CHECK(pixel(down, x, y) == (y < 82 ? pixel(up, 239 - x, 81 - y) : pixel(up, x, y))); }
  CHECK(on(at(2028,9,12,12,1), HOLIDAY_PROGRAMMER) == 240 && on(at(2028,9,13,12,1), HOLIDAY_PROGRAMMER) == 0);      // a leap year
  { State b = at(2026,12,25,12,1); b.birthday = true; CHECK(on(b, HOLIDAY_CAKE) == 120 && on(b, HOLIDAY_TREE) == 120); b.month = 7; CHECK(on(b, HOLIDAY_CAKE) == 240); }
  { State both = at(2026,4,12,12,1); both.easter = 2; CHECK(on(both, HOLIDAY_ROCKET) == 120 && on(both, HOLIDAY_EGGS) == 120); }
  uint16_t p[16]; State s = at(2026,12,26,2,10); s.level = 0; scenePalette(s, p); for (int i = 0; i < 16; i++) CHECK(p[i] == 0);
  s.level = 255; scenePalette(s, p); CHECK(p[0] == 0); clockPalette(s, p); CHECK(p[0] == 0);
  // New Year ignores night dimming from 23:55 to 00:29; the minutes around it do not.
  auto same = [](State n) { uint16_t a[16], b[16], c[16], d[16]; n.level = 77; n.warmth = 50; scenePalette(n, a); clockPalette(n, c);
    n.level = 255; n.warmth = 0; scenePalette(n, b); clockPalette(n, d); return !memcmp(a, b, 32) && !memcmp(c, d, 32); };
  CHECK(!same(at(2026,12,31,23,54))); CHECK(same(at(2026,12,31,23,55))); CHECK(same(at(2027,1,1,0,0)));
  CHECK(same(at(2027,1,1,0,29))); CHECK(!same(at(2027,1,1,0,30))); CHECK(!same(at(2026,12,25,23,55)));
  // The dot changes only its own corner. Every scene stays inside a guarded buffer.
  static uint8_t g[kBufBytes + 64], a[kBufBytes]; int codes[] = {0,1,3,45,51,61,65,71,75,80,95,99,kNoWeather}; long frames = 0;
  for (int c : codes) for (int day = 0; day < 2; day++) for (int hol = 1; hol < HOLIDAY_COUNT; hol++) for (uint32_t ms = 0; ms < 30000; ms += hol < 4 ? 370 : 1130) {
    s = at(2026,12,26,2,10); s.ms = ms + (ms % 3 ? 0 : 4000000000u); s.wmo = c; s.isDay = day; s.holiday = (Holiday)hol; s.wind = ms % 90; s.temp = -12;
    memset(g, 0xAA, sizeof g); drawScene(s, g + 32); memcpy(a, g + 32, kBufBytes); s.event = true; drawScene(s, g + 32);
    for (int i = 0; i < 32; i++) CHECK(g[i] == 0xAA && g[kBufBytes + 32 + i] == 0xAA);
    for (int i = 0; i < kBufBytes; i++) if (a[i] != g[32 + i]) { int x = i * 2 % 240, y = i / 120; if (!(x >= 213 && y <= 25)) { CHECK(!"dot outside its corner"); break; } }
    drawClock(s, g + 32); frames++;
  }
  printf("%s, %ld frames, buffer %d bytes, fonts %u bytes\n", bad ? "FAILED" : "all passed", frames, kBufBytes, fontBytes()); return bad != 0;
}
