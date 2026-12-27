// Shows JPEG photos of exactly 240 x 240 pixels, as the gallery page makes them (baseline). Portable like
// scene.h. A photo is unpacked in bands from top to bottom, so it never has to fit into the memory as a whole.
#pragma once
#include <stdint.h>

const int kPhotoW = 240, kPhotoBytes = 24 * 1024;      // the largest file that is accepted

struct Photo {
  uint16_t band[16 * kPhotoW];                   // RGB565, ready for the screen
  int (*read)(void* from, uint8_t* to, int bytes); void* from;
  uint8_t in[256]; int have, at;
  uint32_t bits; int count; bool bad;
  struct Codes { uint16_t count[17]; uint8_t symbols[162]; } codes[4];      // DC and AC, for brightness and colour
  uint8_t quant[2][64], pixels[6][64], use[3]; int16_t block[64]; int before[3];
  int every, left;                               // squares between two restart marks, which Apple writes, or 0
  uint8_t wide, high; int y;                     // brightness blocks in one square, 1 or 2; next row
};

bool photoOpen(Photo&, int (*read)(void*, uint8_t*, int), void* from);      // false if it is not such a photo
int photoBand(Photo&, uint8_t level);            // fills the band; its number of rows, 0 at the end or if the file is damaged
