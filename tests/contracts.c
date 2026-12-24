// SPDX-License-Identifier: GPL-3.0-only

// The skip rules, and the Now Playing hook of main.c against a fake player.

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main.c"

// The settings of the extension, by key.
static int32_t setting[5];

int32_t(rv_setting_get_int)(rv_extension_handle handle, uint16_t key)
{
    assert(handle == self);
    assert(key >= KEY_PODCAST_NEXT && key <= KEY_AUDIOBOOK_PREVIOUS);
    return setting[key];
}

// The core: whether it has the named sites of the headphone remote, and what
// the entry bound.
static struct {
    int has_sites, bound;
    uint32_t sites[2];
    const void *handlers[2];
} core;

int(rv_hook_bind)(rv_extension_handle handle, const struct rv_hook *hook)
{
    assert(handle == self && hook->site < RV_RAW_SITE(0));
    if (core.bound >= core.has_sites)
        return RV_BAD_SITE;
    core.sites[core.bound] = hook->site;
    core.handlers[core.bound++] = hook->handler;
    return RV_OK;
}

// The stock action: counted, with the arguments it got.
static struct {
    int calls;
    uint32_t controller, argument;
} stock;

uint32_t(rv_hook_next)(const void *next, uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                       uint32_t e, uint32_t f)
{
    (void)b;
    assert(next == &stock && !d && !e && !f);
    stock.calls++;
    stock.controller = a;
    stock.argument = c;
    return 1;
}

// The player: one track, with its kind, position and duration. Locks and
// items are counted, so the tests see that each one is released.
static struct {
    int loaded, locks, items, seeks;
    uint32_t kind, position, duration, sought;
} fake;

static _Alignas(8) uint8_t player[MediaPlayer_mutex + 64];
static _Alignas(8) uint8_t track_record[MediaRecord_media_kind + 4];
static uintptr_t methods[MediaItem_duration_method / sizeof(void *) + 1];

static uint32_t get_duration(const void *item)
{
    assert(RV_FIELD(item, MediaItem_record, void *) == track_record);
    return fake.duration;
}

void *MediaPlayer_GetInstance(void)
{
    return player;
}

int Mutex_Lock(void *mutex)
{
    assert(mutex == player + MediaPlayer_mutex);
    fake.locks++;
    return 0;
}

int Mutex_Unlock(void *mutex)
{
    assert(mutex == player + MediaPlayer_mutex && fake.locks > 0);
    fake.locks--;
    return 0;
}

struct MediaItem *MediaItem_InitFromRecord(struct MediaItem *item, void *record,
                                           uint8_t flags)
{
    (void)flags;
    memset(item, 0, MediaItem_bytes);
    RV_FIELD(item, 0, void *) = methods;
    RV_FIELD(item, MediaItem_record, void *) = record;
    fake.items++;
    return item;
}

void MediaItem_Destroy(struct MediaItem *item)
{
    (void)item;
    assert(fake.items > 0);
    fake.items--;
}

int MediaPlayer_GetCurrentItem(void *p, struct MediaItem *item)
{
    assert(p == player && fake.locks > 0);
    if (fake.loaded)
        RV_FIELD(item, MediaItem_record, void *) = track_record;
    return fake.loaded;
}

int MediaItem_IsValid(struct MediaItem *item)
{
    return RV_FIELD(item, MediaItem_record, void *) == track_record;
}

uint32_t MediaPlayer_GetPosition(void *p)
{
    assert(p == player && fake.locks > 0);
    return fake.position;
}

int MediaPlayer_Seek(void *p, uint32_t position_ms)
{
    assert(p == player && fake.locks > 0);
    fake.seeks++;
    fake.sought = position_ms;
    return 0;
}

// A loaded track of `kind` at `position` of `duration`, in ms.
static void load(uint32_t kind, uint32_t position, uint32_t duration)
{
    memset(&fake, 0, sizeof fake);
    memset(&stock, 0, sizeof stock);
    fake.loaded = 1;
    fake.kind = kind;
    fake.position = position;
    fake.duration = duration;
    RV_FIELD(track_record, MediaRecord_media_kind, uint32_t) = kind;
}

static uint32_t press(const char *name, uint32_t argument)
{
    return action(0x1234, name, argument, &stock);
}

// After each press: every lock and item is released.
static void released(void)
{
    assert(fake.locks == 0 && fake.items == 0);
}

static void sought(uint32_t position)
{
    assert(stock.calls == 0 && fake.seeks == 1 && fake.sought == position);
    released();
}

static void stock_ran(void)
{
    assert(stock.calls == 1 && stock.controller == 0x1234 && fake.seeks == 0);
    released();
}

static void test_rules(void)
{
    static const uint32_t seconds[SKIP_CHOICES] = {0, 5, 10, 15, 30, 45, 60, 75, 90};
    for (int32_t choice = 0; choice < SKIP_CHOICES; choice++)
        assert(skip_seconds(choice) == seconds[choice]);
    assert(skip_seconds(-1) == 0 && skip_seconds(SKIP_CHOICES) == 0);

    assert(skip_kind(MediaKind_Podcast) == SKIP_GROUP_PODCAST);
    assert(skip_kind(MediaKind_Podcast | MediaKind_Audiobook) == SKIP_GROUP_PODCAST);
    assert(skip_kind(MediaKind_Audiobook) == SKIP_GROUP_AUDIOBOOK);
    assert(skip_kind(MediaKind_Music) == SKIP_GROUP_NONE);
    assert(skip_kind(MediaKind_ITunesU) == SKIP_GROUP_NONE);
    assert(skip_kind(0) == SKIP_GROUP_NONE);
    static const uint32_t videos[] = {MediaKind_Movie, MediaKind_MusicVideo, MediaKind_TVShow,
                                      MediaKind_Rental};
    for (size_t i = 0; i < sizeof videos / sizeof videos[0]; i++) {
        assert(skip_kind(MediaKind_Podcast | videos[i]) == SKIP_GROUP_NONE);
        assert(skip_kind(MediaKind_Audiobook | videos[i]) == SKIP_GROUP_NONE);
    }

    uint32_t target = 7;
    assert(skip_target(60000, 600000, 30000, 1, &target) && target == 90000);
    assert(skip_target(0, 600000, 5000, 1, &target) && target == 5000);
    // Ahead to or past the end: the stock next track.
    target = 7;
    assert(!skip_target(570000, 600000, 30000, 1, &target) && target == 7);
    assert(!skip_target(590000, 600000, 30000, 1, &target) && target == 7);
    assert(!skip_target(600000, 600000, 5000, 1, &target));
    assert(!skip_target(700000, 600000, 5000, 1, &target));
    assert(!skip_target(0, 0, 5000, 1, &target));
    assert(skip_target(569999, 600000, 30000, 1, &target) && target == 599999);
    // Back: never before the start.
    assert(skip_target(100000, 600000, 10000, 0, &target) && target == 90000);
    assert(skip_target(10000, 600000, 15000, 0, &target) && target == 0);
    assert(skip_target(15000, 600000, 15000, 0, &target) && target == 0);
    assert(skip_target(0, 0, 30000, 0, &target) && target == 0);
}

static void set_all(int32_t choice)
{
    for (int key = KEY_PODCAST_NEXT; key <= KEY_AUDIOBOOK_PREVIOUS; key++)
        setting[key] = choice;
}

static void test_stock_by_default(void)
{
    set_all(0);
    static const uint32_t kinds[] = {MediaKind_Podcast, MediaKind_Audiobook};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        load(kinds[i], 60000, 600000);
        assert(press("NextTrack", 0) == 1);
        stock_ran();
        load(kinds[i], 60000, 600000);
        assert(press("PrevTrack", 0) == 1);
        stock_ran();
    }
}

static void test_podcast(void)
{
    set_all(0);
    setting[KEY_PODCAST_NEXT] = 4;     // 30 seconds
    setting[KEY_PODCAST_PREVIOUS] = 2; // 10 seconds
    load(MediaKind_Podcast, 60000, 600000);
    assert(press("NextTrack", 0) == 1);
    sought(90000);
    load(MediaKind_Podcast, 60000, 600000);
    assert(press("PrevTrack", 0) == 1);
    sought(50000);
    load(MediaKind_Podcast, 4000, 600000);
    assert(press("PrevTrack", 0) == 1);
    sought(0);
    // The end is near: Next goes to the next track.
    load(MediaKind_Podcast, 580000, 600000);
    assert(press("NextTrack", 0) == 1);
    stock_ran();

    // The two buttons have their own settings.
    setting[KEY_PODCAST_NEXT] = 1;     // 5 seconds
    setting[KEY_PODCAST_PREVIOUS] = 0; // stock
    load(MediaKind_Podcast, 60000, 600000);
    press("NextTrack", 0);
    sought(65000);
    load(MediaKind_Podcast, 60000, 600000);
    press("PrevTrack", 0);
    stock_ran();
    setting[KEY_PODCAST_NEXT] = 3; // 15 seconds
    load(MediaKind_Podcast, 60000, 600000);
    press("NextTrack", 0);
    sought(75000);
}

static void test_audiobook(void)
{
    set_all(0);
    setting[KEY_AUDIOBOOK_NEXT] = 4;     // 30 seconds
    setting[KEY_AUDIOBOOK_PREVIOUS] = 1; // 5 seconds
    load(MediaKind_Audiobook, 60000, 3600000);
    assert(press("NextTrack", 0) == 1);
    sought(90000);
    load(MediaKind_Audiobook, 60000, 3600000);
    assert(press("PrevTrack", 0) == 1);
    sought(55000);
    load(MediaKind_Audiobook, 3000, 3600000);
    press("PrevTrack", 0);
    sought(0);
    // The end is near: Next runs the stock action.
    load(MediaKind_Audiobook, 3590000, 3600000);
    press("NextTrack", 0);
    stock_ran();
    // The audiobook settings do not apply to a podcast.
    load(MediaKind_Podcast, 60000, 600000);
    press("NextTrack", 0);
    stock_ran();
    load(MediaKind_Podcast, 60000, 600000);
    press("PrevTrack", 0);
    stock_ran();

    // The podcast settings do not apply to an audiobook.
    set_all(0);
    setting[KEY_PODCAST_NEXT] = 2; // 10 seconds
    load(MediaKind_Audiobook, 60000, 600000);
    press("NextTrack", 0);
    stock_ran();
    load(MediaKind_Podcast, 60000, 600000);
    press("NextTrack", 0);
    sought(70000);
    // A track with the two bits uses the podcast settings.
    setting[KEY_AUDIOBOOK_NEXT] = 4;
    load(MediaKind_Podcast | MediaKind_Audiobook, 60000, 600000);
    press("NextTrack", 0);
    sought(70000);
}

static void test_other_tracks(void)
{
    set_all(4);
    static const uint32_t kinds[] = {
        MediaKind_Music, MediaKind_ITunesU, MediaKind_Podcast | MediaKind_Movie,
        MediaKind_Podcast | MediaKind_TVShow, MediaKind_Audiobook | MediaKind_Movie};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        load(kinds[i], 60000, 600000);
        press("NextTrack", 0);
        stock_ran();
        load(kinds[i], 60000, 600000);
        press("PrevTrack", 0);
        stock_ran();
    }
    // Nothing in the player.
    load(MediaKind_Podcast, 60000, 600000);
    fake.loaded = 0;
    press("NextTrack", 0);
    stock_ran();
}

static void test_other_actions(void)
{
    set_all(4);
    // A query only asks: the stock controller answers it.
    load(MediaKind_Podcast, 60000, 600000);
    assert(press("NextTrack", ActionSupportQuery) == 1);
    stock_ran();
    assert(stock.argument == ActionSupportQuery);
    static const char *const names[] = {"StartFastForward", "StartRewind", "StopFFRew",
                                        "NextChapter", "PrevChapter", "HandlePlayPause",
                                        "NextTrackX", "Next"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        load(MediaKind_Podcast, 60000, 600000);
        press(names[i], 9);
        stock_ran();
        assert(stock.argument == 9);
    }
    load(MediaKind_Podcast, 60000, 600000);
    press(NULL, 0);
    stock_ran();
}

// The headphone remote: the double and triple click handlers call the stock
// track change with the controller.
static void test_remote(void)
{
    set_all(0);
    setting[KEY_PODCAST_NEXT] = 4;     // 30 seconds
    setting[KEY_PODCAST_PREVIOUS] = 2; // 10 seconds
    load(MediaKind_Podcast, 60000, 600000);
    remote_next(0x1234, &stock);
    sought(90000);
    load(MediaKind_Podcast, 60000, 600000);
    remote_previous(0x1234, &stock);
    sought(50000);
    // The end is near: the stock next track.
    load(MediaKind_Podcast, 580000, 600000);
    remote_next(0x1234, &stock);
    stock_ran();
    // Default keeps the stock track change.
    setting[KEY_AUDIOBOOK_NEXT] = 0;
    setting[KEY_AUDIOBOOK_PREVIOUS] = 3; // 15 seconds
    load(MediaKind_Audiobook, 60000, 600000);
    remote_next(0x1234, &stock);
    stock_ran();
    load(MediaKind_Audiobook, 60000, 600000);
    remote_previous(0x1234, &stock);
    sought(45000);
    // Music and nothing in the player keep the stock track change.
    load(MediaKind_Music, 60000, 600000);
    remote_next(0x1234, &stock);
    stock_ran();
    load(MediaKind_Podcast, 60000, 600000);
    fake.loaded = 0;
    remote_previous(0x1234, &stock);
    stock_ran();
}

static void test_descriptor(void)
{
    const struct rv_descriptor *d = rv_module_entry((rv_extension_handle)&stock);
    assert(self == (rv_extension_handle)&stock);
    assert(d->size == sizeof *d && d->hook_count == 4 && d->setting_count == 4);
    assert(core.bound == 0);
    assert(d->hooks[2].site == RV_RAW_SITE(0) && d->hooks[3].site == RV_RAW_SITE(1));
    assert(d->hooks[2].handler == (void *)remote_next);
    assert(d->hooks[3].handler == (void *)remote_previous);
    assert(d->screen_count == 3 && d->entry_count == 1);
    for (uint32_t i = 0; i < d->setting_count; i++) {
        assert(d->settings[i].key == KEY_PODCAST_NEXT + i);
        assert(d->settings[i].fallback == 0 && d->settings[i].maximum == SKIP_CHOICES - 1);
        assert(d->settings[i].label_count == SKIP_CHOICES);
        assert(!d->settings[i].label_text);
    }
    for (uint32_t i = 0; i < d->setting_count; i++) {
        assert(d->settings[i].labels[0] == RV_TEXT_STOCK(default));
        assert(d->settings[i].labels[8] == RV_TEXT(seconds, s90));
    }
}

// A core with the named sites binds those, and gets no raw site to refuse.
static void test_named_sites(void)
{
    // One site only: the raw hooks stay, so the core reports the failure.
    core.has_sites = 1;
    assert(rv_module_entry((rv_extension_handle)&stock)->hook_count == 4);

    core.bound = 0;
    core.has_sites = 2;
    const struct rv_descriptor *d = rv_module_entry((rv_extension_handle)&stock);
    assert(core.bound == 2 && core.sites[0] == 0x2173aba8 && core.sites[1] == 0xee592ed7);
    assert(core.handlers[0] == (void *)remote_next);
    assert(core.handlers[1] == (void *)remote_previous);
    assert(d->hook_count == 2);
    for (uint32_t i = 0; i < d->hook_count; i++)
        assert(d->hooks[i].site < RV_RAW_SITE(0) && d->hooks[i].handler == (void *)action);
}

int main(void)
{
    RV_FIELD(methods, MediaItem_duration_method, void *) = (void *)get_duration;
    test_descriptor();
    test_named_sites();
    test_rules();
    test_stock_by_default();
    test_podcast();
    test_audiobook();
    test_other_tracks();
    test_other_actions();
    test_remote();
    return 0;
}
