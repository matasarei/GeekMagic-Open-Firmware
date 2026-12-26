// SPDX-License-Identifier: GPL-3.0-or-later
// Lines sent in pieces must arrive complete, in order, high byte first, and never while the port is busy.
#include <cstdio>
#include <feed.h>
#include "display/ScreenFeed.h"

FakeSpi spi;

int main() {
    alignas(4) static uint16_t lines[2][240];
    std::mt19937 dice(1);
    std::vector<uint8_t> expected;
    for (int y = 0; y < 4000; y++) {
        uint16_t* line = lines[y & 1];
        for (int x = 0; x < 240; x++) {
            line[x] = dice();
            expected.push_back(line[x] >> 8);
            expected.push_back(line[x] & 255);
            if (dice() % 5 == 0) { feedScreen(); }
        }
        ScreenFeed::start(line);
        if (dice() % 4 == 0) { ScreenFeed::finish(); if (feedLeft != 0 || spi.busy != 0) { printf("FAILED: not finished\n"); return 1; } }
    }
    ScreenFeed::finish();
    if (spi.sent != expected || spi.early != 0) { printf("FAILED: %zu of %zu bytes, %d too early\n", spi.sent.size(), expected.size(), spi.early); return 1; }
    printf("all passed: %zu bytes sent to the screen in order\n", expected.size());
}
