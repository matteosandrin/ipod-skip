// SPDX-License-Identifier: GPL-3.0-only

// Skip: on Now Playing, Next and Previous can skip ahead or back in
// an audio podcast episode or an audiobook by a set time, in place of a track
// or chapter change.
// The Now Playing layouts bind the two buttons to the actions "NextTrack"
// and "PrevTrack". No other screen of firmware 2.0.5 changes the track with
// them. In a track with chapters, these actions change the chapter.
// The headphone remote skips too, on all screens: a double click of its center
// button is Next, a triple click is Previous.

#include "skip.h"
#include "osos-2.0.5.h"
#include "rv_api.h"
#include "rv_libc.h"
#include "rv_media.h"
#include "rv_menus.h"
#include "rv_sites.h"
#include "rv_ui.h"

enum {
    KEY_PODCAST_NEXT = 1,
    KEY_PODCAST_PREVIOUS = 2,
    KEY_AUDIOBOOK_NEXT = 3,
    KEY_AUDIOBOOK_PREVIOUS = 4,
    // An action with this argument only asks if the controller has it.
    ACTION_QUERY = 0xdeadbeef,
};

// The core has these two sites from API 2.23. The SDK of v0.5.5 does not.
#ifndef RV_SITE_SilverGlobalController_MikeyCenterDoubleClick_HandleNext_call
#define RV_SITE_SilverGlobalController_MikeyCenterDoubleClick_HandleNext_call 0x2173aba8
#define RV_SITE_SilverGlobalController_MikeyCenterTripleClick_HandlePrevious_call 0xee592ed7
#endif

// The texts are keys of translations/en.toml.
// The four settings share the labels. The captions tell what "Default" does.
static const rv_text_id choice_labels[] = {
    RV_TEXT_STOCK(default),
    RV_TEXT(seconds, s5), RV_TEXT(seconds, s10), RV_TEXT(seconds, s15), RV_TEXT(seconds, s30),
    RV_TEXT(seconds, s45), RV_TEXT(seconds, s60), RV_TEXT(seconds, s75), RV_TEXT(seconds, s90)};
static const rv_text_id podcast_next_captions[] = {
    RV_TEXT(ahead, track),
    RV_TEXT(ahead, s5), RV_TEXT(ahead, s10), RV_TEXT(ahead, s15), RV_TEXT(ahead, s30),
    RV_TEXT(ahead, s45), RV_TEXT(ahead, s60), RV_TEXT(ahead, s75), RV_TEXT(ahead, s90)};
static const rv_text_id podcast_previous_captions[] = {
    RV_TEXT(back, track),
    RV_TEXT(back, s5), RV_TEXT(back, s10), RV_TEXT(back, s15), RV_TEXT(back, s30),
    RV_TEXT(back, s45), RV_TEXT(back, s60), RV_TEXT(back, s75), RV_TEXT(back, s90)};
static const rv_text_id audiobook_next_captions[] = {
    RV_TEXT(ahead, chapter),
    RV_TEXT(ahead, s5), RV_TEXT(ahead, s10), RV_TEXT(ahead, s15), RV_TEXT(ahead, s30),
    RV_TEXT(ahead, s45), RV_TEXT(ahead, s60), RV_TEXT(ahead, s75), RV_TEXT(ahead, s90)};
static const rv_text_id audiobook_previous_captions[] = {
    RV_TEXT(back, chapter),
    RV_TEXT(back, s5), RV_TEXT(back, s10), RV_TEXT(back, s15), RV_TEXT(back, s30),
    RV_TEXT(back, s45), RV_TEXT(back, s60), RV_TEXT(back, s75), RV_TEXT(back, s90)};
_Static_assert(RV_COUNT(choice_labels) == SKIP_CHOICES, "a label for each choice");
_Static_assert(RV_COUNT(podcast_next_captions) == SKIP_CHOICES, "a caption for each choice");
_Static_assert(RV_COUNT(podcast_previous_captions) == SKIP_CHOICES, "a caption for each choice");
_Static_assert(RV_COUNT(audiobook_next_captions) == SKIP_CHOICES, "a caption for each choice");
_Static_assert(RV_COUNT(audiobook_previous_captions) == SKIP_CHOICES,
               "a caption for each choice");
static rv_extension_handle self;

// Seeks the episode or audiobook in the player. Returns 0 when the player has
// no track that skips, when the button keeps the stock action for that kind
// of track, or when the stock track change must run.
static int skip(int forward)
{
    // Read the settings before the player is locked.
    uint32_t podcast_seconds = skip_seconds(
        rv_setting_get_int(self, forward ? KEY_PODCAST_NEXT : KEY_PODCAST_PREVIOUS));
    uint32_t audiobook_seconds = skip_seconds(
        rv_setting_get_int(self, forward ? KEY_AUDIOBOOK_NEXT : KEY_AUDIOBOOK_PREVIOUS));
    if (!podcast_seconds && !audiobook_seconds)
        return 0;
    uint32_t item[MediaItem_bytes / 4];
    int done = 0;
    void *player = rv_player_lock();
    rv_player_current(player, rv_media_item(item));
    if (rv_item_valid(item)) {
        void *record = RV_FIELD(item, MediaItem_record, void *);
        enum skip_group group = skip_kind(RV_FIELD(record, MediaRecord_media_kind, uint32_t));
        uint32_t seconds = group == SKIP_GROUP_PODCAST     ? podcast_seconds
                           : group == SKIP_GROUP_AUDIOBOOK ? audiobook_seconds
                                                           : 0;
        uint32_t duration = rv_item_value(item, MediaItem_duration_method);
        uint32_t target;
        if (seconds && skip_target(MediaPlayer_GetPosition(player), duration, seconds * 1000,
                                   forward, &target)) {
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

// The headphone remote sends its clicks to the global controller on all
// screens. Its handlers call the stock track change here.
static uint32_t remote_next(uintptr_t controller, const void *next)
{
    if (skip(1))
        return 0;
    return rv_hook_next(next, controller, 0, 0, 0, 0, 0);
}

static uint32_t remote_previous(uintptr_t controller, const void *next)
{
    if (skip(0))
        return 0;
    return rv_hook_next(next, controller, 0, 0, 0, 0, 0);
}

static const struct rv_hook hooks[] = {
    RV_HOOK_FILTER(RV_SITE_NowPlaying_Action_slot, action),
    RV_HOOK_FILTER(RV_SITE_NowPlaying_SecondaryAction_slot, action),
    // The [[site]] tables of manifest.toml, in order. Keep these last: a core
    // with the named sites refuses them, and rv_module_entry leaves them out.
    RV_HOOK_FILTER(RV_RAW_SITE(0), remote_next),
    RV_HOOK_FILTER(RV_RAW_SITE(1), remote_previous),
};

// The same two calls as named sites.
static const struct rv_hook remote_hooks[] = {
    RV_HOOK_FILTER(RV_SITE_SilverGlobalController_MikeyCenterDoubleClick_HandleNext_call,
                   remote_next),
    RV_HOOK_FILTER(RV_SITE_SilverGlobalController_MikeyCenterTripleClick_HandlePrevious_call,
                   remote_previous),
};

static const struct rv_setting settings[] = {
    RV_SETTING_CHOICE(KEY_PODCAST_NEXT, RV_TEXT(next), 0, choice_labels,
                      .captions = podcast_next_captions),
    RV_SETTING_CHOICE(KEY_PODCAST_PREVIOUS, RV_TEXT(previous), 0, choice_labels,
                      .captions = podcast_previous_captions),
    RV_SETTING_CHOICE(KEY_AUDIOBOOK_NEXT, RV_TEXT(next), 0, choice_labels,
                      .captions = audiobook_next_captions),
    RV_SETTING_CHOICE(KEY_AUDIOBOOK_PREVIOUS, RV_TEXT(previous), 0, choice_labels,
                      .captions = audiobook_previous_captions),
};

static const struct rv_row skip_rows[] = {
    RV_ROW_PUSH(RV_TEXT(podcasts), "podcasts", .id = "podcasts"),
    RV_ROW_PUSH(RV_TEXT_STOCK(audiobooks), "audiobooks", .id = "audiobooks"),
};

static const struct rv_pane skip_panes[] = {
    {.caption = RV_TEXT(within_episodes), .bitmap = RV_BITMAP("settings-skip")},
    {.caption = RV_TEXT(within_audiobooks), .bitmap = RV_BITMAP("settings-skip")},
};
_Static_assert(RV_COUNT(skip_panes) == RV_COUNT(skip_rows), "a pane for each row");

static const struct rv_row podcast_rows[] = {
    RV_ROW_SETTING(RV_TEXT(next), KEY_PODCAST_NEXT, .id = "podcast-next"),
    RV_ROW_SETTING(RV_TEXT(previous), KEY_PODCAST_PREVIOUS, .id = "podcast-previous"),
};

static const struct rv_pane podcast_panes[] = {
    {.caption_setting = KEY_PODCAST_NEXT, .bitmap = RV_BITMAP("settings-skip")},
    {.caption_setting = KEY_PODCAST_PREVIOUS, .bitmap = RV_BITMAP("settings-skip")},
};
_Static_assert(RV_COUNT(podcast_panes) == RV_COUNT(podcast_rows), "a pane for each row");

static const struct rv_row audiobook_rows[] = {
    RV_ROW_SETTING(RV_TEXT(next), KEY_AUDIOBOOK_NEXT, .id = "audiobook-next"),
    RV_ROW_SETTING(RV_TEXT(previous), KEY_AUDIOBOOK_PREVIOUS, .id = "audiobook-previous"),
};

static const struct rv_pane audiobook_panes[] = {
    {.caption_setting = KEY_AUDIOBOOK_NEXT, .bitmap = RV_BITMAP("settings-skip")},
    {.caption_setting = KEY_AUDIOBOOK_PREVIOUS, .bitmap = RV_BITMAP("settings-skip")},
};
_Static_assert(RV_COUNT(audiobook_panes) == RV_COUNT(audiobook_rows), "a pane for each row");

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST_PANES("skip", RV_TEXT(skip), skip_rows, skip_panes),
    RV_SCREEN_LIST_PANES("podcasts", RV_TEXT(podcasts), podcast_rows, podcast_panes),
    RV_SCREEN_LIST_PANES("audiobooks", RV_TEXT_STOCK(audiobooks), audiobook_rows, audiobook_panes),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_AUDIOBOOKS, RV_ROW_PUSH(RV_TEXT(skip), "skip"),
                  .pane = RV_PANE(.caption = RV_TEXT(podcasts_and_audiobooks),
                                  .bitmap = RV_BITMAP("settings-skip"))),
};

static struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_HOOKS(hooks),
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle handle)
{
    self = handle;
    if (rv_hook_bind(self, &remote_hooks[0]) == RV_OK &&
        rv_hook_bind(self, &remote_hooks[1]) == RV_OK)
        extension.hook_count = RV_COUNT(hooks) - RV_COUNT(remote_hooks);
    return &extension;
}
