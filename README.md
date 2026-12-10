# Skip

Changes what the Next and Previous buttons do on Now Playing while an audio podcast episode or an audiobook plays. Each button can keep its stock track or chapter change, or skip 5, 10, 15, 30, 45, 60, 75 or 90 seconds, ahead for Next and back for Previous. Podcasts and audiobooks have their own settings, and the two buttons have their own setting in each.

| Setting | Choices | Default |
|---|---|---|
| Settings > Skip > Podcasts > Next | Default (Next Track), 5, 10, 15, 30, 45, 60, 75 or 90 Seconds | Default |
| Settings > Skip > Podcasts > Previous | Default (Previous Track), 5, 10, 15, 30, 45, 60, 75 or 90 Seconds | Default |
| Settings > Skip > Audiobooks > Next | Default (Next Chapter), 5, 10, 15, 30, 45, 60, 75 or 90 Seconds | Default |
| Settings > Skip > Audiobooks > Previous | Default (Previous Chapter), 5, 10, 15, 30, 45, 60, 75 or 90 Seconds | Default |

Default is the stock action. On the choice screen, the pane tells what it does, such as "Go to the Next Track". The rows show a skip as "30s", and the choice screen shows "30 Seconds".

Details:

- Only audio podcast episodes and audiobooks skip. Music, iTunes U, video podcasts and other videos keep the stock buttons.
- A track that is both a podcast and an audiobook uses the podcast settings.
- A skip ahead that reaches the end of the track runs the stock Next action, as the end of the track does.
- A skip back stops at the start of the track. A skip can cross a chapter mark.
- A press and hold still fast-forwards or rewinds.
- Next Track and Previous Track are the stock actions: Previous goes back to the start of the episode, or to the previous track near its start.
- Next Chapter and Previous Chapter are also the stock actions. In an audiobook with chapters, the stock `NextTrack` and `PrevTrack` change the chapter. In an audiobook without chapters, they change the track.

| | |
|---|---|
| Default | on, with all buttons on their stock actions |
| Memory | image only |
| Settings | Podcasts: Next, Previous. Audiobooks: Next, Previous |

## How the buttons change

In firmware 2.0.5, only the Now Playing layouts bind Next and Previous to a track change: a press sends the action `NextTrack` or `PrevTrack` to the Now Playing controller. Other screens use the two buttons for their own controls, or not at all. The extension filters the actions of that controller:

| Site | Use |
|---|---|
| `NowPlaying_Action_slot` | `NextTrack` and `PrevTrack`: in an audio podcast episode or an audiobook, a seek of the player in place of the track or chapter change |
| `NowPlaying_SecondaryAction_slot` | the same, for the other Now Playing controller class that uses Apple's handler |

Both are named, shared sites, so the extension needs no raw site. The seek is `MediaPlayer_Seek` with the player locked, as in Chapter Menu. The track kind is `MediaRecord_media_kind` of the playing item: the podcast or audiobook bit, without a video bit.

In 2.0.5 the stock `NextTrack` handler (`NowPlaying_HandleNextTrack`, `0x0820dae8`) calls the same player method as `NextChapter` (`0x0820cc0c`): vtable `+0xc0` with mode 2. So the audio Now Playing goes to the next chapter of an audiobook through `NextTrack`, and the same filter covers audiobooks.

## Build

```sh
make all
```

The Makefile uses the SDK in `sdk/` and `arm-none-eabi-` by default. Set `SDK=` or `CROSS_COMPILE=` to use others.

Use the SDK of the RepriseOS release that the iPod runs: a package from a newer SDK does not load. The manifest's `api = "2.4"` is for RepriseOS 0.5.0 and 0.5.1. `sdk/` is not in git. To make it again:

```sh
git -C /path/to/repriseos archive v0.5.1 rvx-sdk | tar -x -C /tmp && mv /tmp/rvx-sdk sdk
```

The package is `build/skip.rvx`. Copy it to `/Reprise/Extensions/` on the iPod, restart, and switch it on in Settings > Extensions.

This extension was called Podcast Skip, with the id `podcast-skip`. The core keeps settings under the id, so the old settings do not carry over. Delete `/Reprise/Extensions/podcast-skip.rvx` from the iPod, or the two extensions both filter Next and Previous.

## Tests

```sh
python3 tests/run.py
```

The tests build `main.c` for the host against a fake player. They check the skip rules, which tracks skip, the four settings and that every other action stays stock. Set `SANITIZE=undefined` on a machine where the address sanitizer does not start.

## Icon

`assets/settings-skip.svg` is the silhouette. Make the PNG with `tools/settings_icon.py` of the RepriseOS repository.
