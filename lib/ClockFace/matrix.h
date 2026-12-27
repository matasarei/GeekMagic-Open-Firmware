// Matrix rain on the full 240 x 240 screen. Portable like scene.h. The signs stand still in a grid and light runs down
// over them, as in the film. Only cells that change are drawn, so it needs no picture buffer.
#pragma once
#include <stdint.h>

const int kMatrixCols = 10, kMatrixRows = 8, kSignW = 24, kSignH = 30, kSignPixels = kSignW * kSignH, kMatrixSignBytes = 64 * kSignPixels / 4;

void matrixReset(uint32_t seed);
void matrixStep(uint32_t elapsedMs);
int matrixNext(int from);                       // the next cell that has to be drawn, -1 if there is none
bool matrixSigns(uint8_t* signs);               // unpacks all signs into kMatrixSignBytes, needed for drawing
void matrixDraw(const uint8_t* signs, int cell, uint8_t level, uint16_t* out);   // kSignPixels pixels RGB565; level 0..255 as in State
void matrixRedraw();                            // draw every cell again
