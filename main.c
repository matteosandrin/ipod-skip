// SPDX-License-Identifier: GPL-3.0-only

// Podcast Skip: on Now Playing, Next and Previous can skip ahead or back in
// an audio podcast episode by a set time, in place of a track change.
// The Now Playing layouts bind the two buttons to the actions "NextTrack"
// and "PrevTrack". No other screen of firmware 2.0.5 changes the track with
// them.

#include "skip.h"
#include "osos-2.0.5.h"
#include "rv_api.h"
#include "rv_libc.h"
#include "rv_media.h"
#include "rv_menus.h"
#include "rv_sites.h"
#include "rv_ui.h"

enum {
    KEY_NEXT = 1,
    KEY_PREVIOUS = 2,
    // An action with this argument only asks if the controller has it.
    ACTION_QUERY = 0xdeadbeef,
};

static const char *const next_labels[] = {"Next Track", "5 Seconds", "10 Seconds",
                                          "15 Seconds", "30 Seconds"};
static const char *const next_captions[] = {
    "Go to the Next Track", "Skip Ahead 5 Seconds", "Skip Ahead 10 Seconds",
    "Skip Ahead 15 Seconds", "Skip Ahead 30 Seconds"};
static const char *const previous_labels[] = {"Previous Track", "5 Seconds", "10 Seconds",
                                              "15 Seconds", "30 Seconds"};
static const char *const previous_captions[] = {
    "Restart or Go to the Previous Track", "Go Back 5 Seconds", "Go Back 10 Seconds",
    "Go Back 15 Seconds", "Go Back 30 Seconds"};
_Static_assert(RV_COUNT(next_labels) == SKIP_CHOICES, "a label for each choice");
_Static_assert(RV_COUNT(next_captions) == SKIP_CHOICES, "a caption for each choice");
_Static_assert(RV_COUNT(previous_labels) == SKIP_CHOICES, "a label for each choice");
_Static_assert(RV_COUNT(previous_captions) == SKIP_CHOICES, "a caption for each choice");
// The narrow rows show the skip as "30s". NULL keeps the declared label.
static const char *const row_labels[] = {NULL, "5s", "10s", "15s", "30s"};
_Static_assert(RV_COUNT(row_labels) == SKIP_CHOICES, "a row label for each choice");

// Rows ask for this label. The choice screen keeps the declared labels.
static const char *row_label(const struct rv_context *ctx, uint32_t value)
{
    (void)ctx;
    return value < SKIP_CHOICES ? row_labels[value] : NULL;
}

static rv_extension_handle self;

// Seeks the episode in the player. Returns 0 when the player has no audio
// podcast episode, when the button keeps the stock action, or when the
// stock track change must run.
static int skip(int forward)
{
    uint32_t seconds =
        skip_seconds(rv_setting_get_int(self, forward ? KEY_NEXT : KEY_PREVIOUS));
    if (!seconds)
        return 0;
    uint32_t item[MediaItem_bytes / 4];
    int done = 0;
    void *player = rv_player_lock();
    rv_player_current(player, rv_media_item(item));
    if (rv_item_valid(item)) {
        void *record = RV_FIELD(item, MediaItem_record, void *);
        uint32_t duration = rv_item_value(item, MediaItem_duration_method);
        uint32_t target;
        if (skip_kind(RV_FIELD(record, MediaRecord_media_kind, uint32_t)) &&
            skip_target(MediaPlayer_GetPosition(player), duration, seconds * 1000, forward,
                        &target)) {
            MediaPlayer_Seek(player, target);
            done = 1;
        }
    }
    rv_player_unlock(player);
    MediaItem_Destroy(rv_media_item(item));
    return done;
}

// The actions of the Now Playing controller. A press and hold sends
// StartFastForward or StartRewind, which stay stock.
static uint32_t action(uintptr_t controller, const char *name, uint32_t argument,
                       const void *next)
{
    if (name && argument != ACTION_QUERY) {
        int forward = !strcmp(name, "NextTrack");
        if ((forward || !strcmp(name, "PrevTrack")) && skip(forward))
            return 1;
    }
    return rv_hook_next(next, controller, (uintptr_t)name, argument, 0, 0, 0);
}

static const struct rv_hook hooks[] = {
    RV_HOOK_FILTER(RV_SITE_NowPlaying_Action_slot, action),
    RV_HOOK_FILTER(RV_SITE_NowPlaying_SecondaryAction_slot, action),
};

static const struct rv_setting settings[] = {
    RV_SETTING_CHOICE(KEY_NEXT, "Next", 0, next_labels, .captions = next_captions,
                      .label_text = row_label),
    RV_SETTING_CHOICE(KEY_PREVIOUS, "Previous", 0, previous_labels,
                      .captions = previous_captions, .label_text = row_label),
};

static const struct rv_row rows[] = {
    RV_ROW_SETTING("Next", KEY_NEXT, .id = "next"),
    RV_ROW_SETTING("Previous", KEY_PREVIOUS, .id = "previous"),
};

static const struct rv_pane panes[] = {
    {.caption_setting = KEY_NEXT, .bitmap = RV_BITMAP("settings-podcast-skip")},
    {.caption_setting = KEY_PREVIOUS, .bitmap = RV_BITMAP("settings-podcast-skip")},
};
_Static_assert(RV_COUNT(panes) == RV_COUNT(rows), "a pane for each row");

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST_PANES("buttons", "Podcast Skip", rows, panes),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_AUDIOBOOKS,
                  RV_ROW_PUSH("Podcast Skip", "buttons"),
                  .pane = RV_PANE(.caption = "Skip Within Episodes",
                                  .bitmap = RV_BITMAP("settings-podcast-skip"))),
};

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_HOOKS(hooks),
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle handle)
{
    self = handle;
    return &extension;
}
