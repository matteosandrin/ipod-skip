// SPDX-License-Identifier: GPL-3.0-only

// The skip rules that do not need Apple code.
// The host tests compile this file as it is.

#ifndef PODCAST_SKIP_H
#define PODCAST_SKIP_H
#include <stdint.h>

enum {
    SKIP_KIND_PODCAST = 0x4,
    // Movie, music video, TV show and rental. These play in the video player.
    SKIP_KIND_VIDEO = 0x8062,
    SKIP_CHOICES = 5,
};

// The skip of each choice of a button setting, in seconds.
// Choice 0 keeps the stock track change.
static const uint8_t skip_choice_seconds[SKIP_CHOICES] = {0, 5, 10, 15, 30};

static inline uint32_t skip_seconds(int32_t choice)
{
    if (choice < 0 || choice >= SKIP_CHOICES)
        return 0;
    return skip_choice_seconds[choice];
}

// The buttons skip in audio podcast episodes only.
static inline int skip_kind(uint32_t kind)
{
    return (kind & SKIP_KIND_PODCAST) && !(kind & SKIP_KIND_VIDEO);
}

// Puts the position to seek to in *target and returns 1. Returns 0 when the
// stock track change must run: a skip ahead to or past the end goes to the
// next track, as the end of the episode does.
static inline int skip_target(uint32_t position_ms, uint32_t duration_ms, uint32_t skip_ms,
                              int forward, uint32_t *target)
{
    if (forward) {
        if (position_ms >= duration_ms || skip_ms >= duration_ms - position_ms)
            return 0;
        *target = position_ms + skip_ms;
        return 1;
    }
    *target = position_ms > skip_ms ? position_ms - skip_ms : 0;
    return 1;
}

#endif
