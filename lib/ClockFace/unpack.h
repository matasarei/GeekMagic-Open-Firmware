// Unpacks deflate data from the program memory: pictures and fonts. Portable like scene.h.
#pragma once
#include <stdint.h>

bool unpack(const uint8_t* packed, int size, uint8_t* out, int bytes);      // false if it is damaged or not exactly that long
