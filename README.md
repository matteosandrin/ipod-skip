# Podcast Skip

Changes what the Next and Previous buttons do on Now Playing while an audio podcast episode plays. Each button can keep its stock track change or skip 5, 10, 15 or 30 seconds, ahead for Next and back for Previous. The two buttons have their own setting.

| Setting | Choices | Default |
|---|---|---|
| Settings > Podcast Skip > Next Button | Next Track, 5, 10, 15 or 30 Seconds | Next Track |
| Settings > Podcast Skip > Previous Button | Previous Track, 5, 10, 15 or 30 Seconds | Previous Track |

Details:

- Only audio podcast episodes skip. Music, audiobooks, iTunes U, video podcasts and other videos keep the stock buttons.
- A skip ahead that reaches the end of the episode goes to the next track, as the end of the episode does.
- A skip back stops at the start of the episode.
- A press and hold still fast-forwards or rewinds.
- Next Track and Previous Track are the stock actions: Previous goes back to the start of the episode, or to the previous track near its start.

| | |
|---|---|
| Default | on, with both buttons on their stock actions |
| Memory | image only |
| Settings | Next Button, Previous Button |

## How the buttons change

In firmware 2.0.5, only the Now Playing layouts bind Next and Previous to a track change: a press sends the action `NextTrack` or `PrevTrack` to the Now Playing controller. Other screens use the two buttons for their own controls, or not at all. The extension filters the actions of that controller:

| Site | Use |
|---|---|
| `NowPlaying_Action_slot` | `NextTrack` and `PrevTrack`: in an audio podcast episode, a seek of the player in place of the track change |
| `NowPlaying_SecondaryAction_slot` | the same, for the other Now Playing controller class that uses Apple's handler |

Both are named, shared sites, so the extension needs no raw site. The seek is `MediaPlayer_Seek` with the player locked, as in Chapter Menu. The track kind is `MediaRecord_media_kind` of the playing item: the podcast bit, without a video bit.

## Build

```sh
make all
```

The Makefile uses the SDK in `sdk/` and `arm-none-eabi-` by default. Set `SDK=` or `CROSS_COMPILE=` to use others.

Use the SDK of the RepriseOS release that the iPod runs: a package from a newer SDK does not load. The manifest's `api = "2.4"` is for RepriseOS 0.5.0 and 0.5.1. `sdk/` is not in git. To make it again:

```sh
git -C /path/to/repriseos archive v0.5.1 rvx-sdk | tar -x -C /tmp && mv /tmp/rvx-sdk sdk
```

The package is `build/podcast-skip.rvx`. Copy it to `/Reprise/Extensions/` on the iPod, restart, and switch it on in Settings > Extensions.

## Tests

```sh
python3 tests/run.py
```

The tests build `main.c` for the host against a fake player. They check the skip rules, which tracks skip, the two settings and that every other action stays stock. Set `SANITIZE=undefined` on a machine where the address sanitizer does not start.

## Icon

`assets/settings-podcast-skip.svg` is the silhouette. Make the PNG with `tools/settings_icon.py` of the RepriseOS repository.
