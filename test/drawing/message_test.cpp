// Every message of the clock must fit on the screen, whole and centred.
#include "../../lib/ClockFace/message.h"
#include <cstdio>
#include <cstring>
#include <string>
static int bad = 0; static long checks = 0;
#define CHECK(x) do { checks++; if (!(x) && bad++ < 9) printf("FAILED line %d: %s\n", __LINE__, #x); } while (0)
static uint16_t screen[240][248];
static void draw(const std::string& t, bool sign, int top, int bottom, FILE* out) {
  static Message m; messageLayout(m, t.c_str(), sign, top, bottom); CHECK(m.height <= bottom - top); size_t kept = 0, want = 0;
  for (int i = 0; i < m.count; i++) { CHECK(m.lines[i].width <= 236); for (int k = 0; k < m.lines[i].length; k++) kept += m.lines[i].text[k] > ' '; }
  for (char c : t) want += c > ' '; CHECK(kept == want);             // no character is lost
  memset(screen, 0, sizeof screen); long lit = 0;
  for (int y = top; y < bottom; y++) { for (int x = 240; x < 248; x++) screen[y][x] = 0xABCD; messageLine(m, y, screen[y]); for (int x = 240; x < 248; x++) CHECK(screen[y][x] == 0xABCD);
    for (int x = 0; x < 240; x++) lit += screen[y][x] != 0; CHECK(!screen[y][0] && !screen[y][239]); }
  CHECK(lit > 200 || t.empty()); if (out) for (auto& r : screen) fwrite(r, 2, 240, out);
}
int main(int c, char** v) {
  FILE* out = c > 1 ? fopen(v[1], "wb") : nullptr;
  const std::string join = "\1Join Wi-Fi:\nCubeRemix\n\1Password:\n$str0ngPa$$w0rd\n\1Then open:\n192.168.4.1", ip = "192.168.100.100";
  draw("\1Updating\nKeep the power on", true, 0, 240, out); draw("\1Update refused\nNothing was changed", true, 0, 240, out);
  draw("Starting", false, 40, 105, out); draw("\1Settings page:\n" + ip, false, 0, 240, out);
  for (const char* p : {"Wrong Wi-Fi password", "Wi-Fi is not set up yet", "Wi-Fi network not found", "The router did not answer"}) draw(std::string(p) + "\n" + join, false, 0, 240, p[3] == 'n' ? out : nullptr);
  draw("\1Rescue mode\n\1Join Wi-Fi:\nCubeRemix\n\1Password:\n$str0ngPa$$w0rd\n\1Then open:\n192.168.4.1", false, 0, 240, out);
  draw("\1Choose your city\n\nOpen in a browser:\n" + ip, false, 0, 240, out); draw("\1Getting the time\n\n" + ip, false, 0, 240, out); draw("Not enough memory", false, 0, 240, nullptr);
  draw("", false, 0, 240, nullptr); draw(std::string(40, 'W'), false, 0, 240, nullptr); draw("a\nb  c \n", false, 0, 240, nullptr);
  printf("message: %s, %ld checks\n", bad ? "FAILED" : "all passed", checks); return bad != 0;
}
