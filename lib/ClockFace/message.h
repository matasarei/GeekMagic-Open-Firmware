// Large text for system messages, centred, with an optional warning sign above it. Portable like scene.h.
#pragma once
#include <stdint.h>

const int kMessageW = 240, kMessageLines = 9;
const char kAmber = 1;                  // as the first character of a line: draw this line in amber
struct Message {
  struct Line { const char* text; uint8_t length, width, scale; int16_t y; bool amber; } lines[kMessageLines];      // points into the text
  uint8_t count;
  bool sign; int16_t signY, height;     // height of everything together
};

// Lines end at '\n' or are wrapped, an empty one is a small gap. A word too
// wide for the screen is drawn smaller. The text must stay alive while it is being drawn.
void messageLayout(Message& m, const char* text, bool warning, int top, int bottom);
void messageLine(const Message& m, int y, uint16_t* out);      // 240 pixels RGB565
