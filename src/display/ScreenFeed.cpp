// SPDX-License-Identifier: GPL-3.0-or-later
#include "display/ScreenFeed.h"

#include <feed.h>

static constexpr int LINE_PIXELS = 240;
static constexpr int PIECE_WORDS = 15;  // two pixels in each; eight equal pieces make a line, the hardware takes up to 16
static constexpr int PIECES = LINE_PIXELS / 2 / PIECE_WORDS;
static constexpr uint32_t PIECE_BITS = PIECE_WORDS * 32;
static constexpr uint32_t ODD_BYTES = 0x00FF00FF;

static_assert(PIECES * PIECE_WORDS * 2 == LINE_PIXELS, "the pieces must make a whole line");

int feedLeft = 0;
static const uint32_t* from = nullptr;

void feedNext() {
    volatile uint32_t* to = &SPI1W0;
    for (int i = 0; i < PIECE_WORDS; i++) {
        const uint32_t two = *from++;
        *to++ = (two & ODD_BYTES) << 8 | (two >> 8 & ODD_BYTES);  // the screen wants the high byte first
    }
    feedLeft--;
    __sync_synchronize();
    SPI1CMD |= SPIBUSY;
}

void ScreenFeed::finish() {
    while (feedLeft != 0) {
        feedScreen();
    }
    while ((SPI1CMD & SPIBUSY) != 0) {
    }
}

void ScreenFeed::start(const uint16_t* line) {
    finish();
    SPI1U1 = (SPI1U1 & ~((SPIMMOSI << SPILMOSI) | (SPIMMISO << SPILMISO))) | ((PIECE_BITS - 1) << SPILMOSI) |
             ((PIECE_BITS - 1) << SPILMISO);
    from = reinterpret_cast<const uint32_t*>(line);
    feedLeft = PIECES;
    feedNext();
}
