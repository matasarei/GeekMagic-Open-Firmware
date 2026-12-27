// Shows JPEG photos of exactly 240 x 240 pixels, as the gallery page makes them (baseline). Portable like
// scene.h. A photo is unpacked in bands from top to bottom, so it never has to fit into the memory as a whole.
// Use: photoOpen(), then photoBand() until it returns 0, and photoLine() for each row of the band.
#pragma once
#include <stdint.h>

const int kPhotoW = 240, kPhotoBytes = 24 * 1024;      // the largest file that is accepted

struct Photo {
  uint16_t lines[2][kPhotoW];                    // for the caller: one line is sent while the next one is made
  uint8_t band[2 * 16 * kPhotoW];                // the unpacked rows: brightness, then both colours from kPhotoW * high * 8
  uint16_t shade[712];                           // brightness -230 to 481, limited and multiplied by the level
  int (*read)(void* from, uint8_t* to, int bytes); void* from;
  uint8_t in[1024]; int have, at;
  uint32_t bits; int count, spare; uint8_t mark; bool bad;     // spare: made up bits after the mark that ended the data
  struct Codes { uint16_t quick[256]; uint16_t count[17]; uint8_t symbols[162]; } codes[4];      // DC and AC, for brightness and colour
  uint8_t quant[2][64], use[3]; int before[3];
  int every, left;                               // squares between two restart marks, which Apple writes, or 0
  uint8_t wide, high; int y;                     // brightness blocks in one square, 1 or 2; next row
};

bool photoOpen(Photo&, int (*read)(void*, uint8_t*, int), void* from, uint8_t level);      // false if it is not such a photo
int photoBand(Photo&);                           // unpacks the next rows; how many, 0 at the end or if the file is damaged
void photoLine(const Photo&, int row, uint16_t* out);      // one row of the band as RGB565
