// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCREEN_FEED_H
#define SCREEN_FEED_H

#include <cstdint>

/**
 * @brief Sends lines of 240 pixels while the next one is being calculated, see lib/ClockFace/feed.h
 *
 * Use it between startWrite() and endWrite() of the display library, after writeAddrWindow(). Call finish() before the
 * library sends anything itself: it switches the command pin, which must not happen in the middle of a line.
 */
class ScreenFeed {
   public:
    /** Waits for the line before, then starts this one. The pixels must stay unchanged until finish() or two starts later. */
    static void start(const uint16_t* line);

    static void finish();
};

#endif  // SCREEN_FEED_H
