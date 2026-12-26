// The screen takes 60 bytes at a time. Drawing functions call feedScreen() every few pixels, which passes on the next
// piece of the line before, so the processor does not wait for the screen. On a computer this does nothing.
#pragma once
#if defined(__xtensa__) || defined(SCREEN_FEED_TEST)
#include <esp8266_peri.h>
#include <stdint.h>
extern int feedLeft;                    // pieces of the line still to be sent
void feedNext();
inline void feedScreen() { if (feedLeft && !(SPI1CMD & SPIBUSY)) feedNext(); }
#else
inline void feedScreen() {}
#endif
