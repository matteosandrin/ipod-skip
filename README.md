# Skip

Skip turns the Next and Previous buttons on your iPod Classic into skip-ahead and skip-back buttons while a podcast or audiobook plays.

![The Next choices: Default and 5 to 90 Seconds, with 30 Seconds highlighted](screenshots/choices.png)

Skip is an extension for [RepriseOS](https://github.com/RepriseOS/repriseos), a custom firmware
for the iPod Classic. RepriseOS keeps Apple's own iPod software and look, and lets you add features to it with extensions like this one.

## Install

1. Install RepriseOS with the [RepriseOS Installer](https://repriseos.com/download/).
2. Connect your iPod and choose **Manage extensions** in the installer. Find Skip in the catalog and install it.
3. Choose **Restart iPod**.

To install by hand, copy `skip.rvx` from the [latest release](https://github.com/matteosandrin/ipod-skip/releases/latest) to `/Reprise/Extensions/` on the iPod, then eject and restart it.

## Set it up

Go to **Settings > Skip**. Podcasts and audiobooks have separate settings, and each has a setting for Next and one for Previous.

For each button, choose 5, 10, 15, 30, 45, 60, 75 or 90 seconds, or **Default** to keep what the button normally does. All buttons start on Default, so Skip changes nothing until you choose a time.

## Good to know

- On the iPod, Skip only changes the buttons on the Now Playing screen. It works only for audio podcasts and audiobooks. Music, videos, video podcasts and iTunes U keep the usual buttons.
- A headphone remote skips too, on all screens: a double click of the center button uses the Next setting, and a triple click uses the Previous setting.
- Press and hold still fast-forwards or rewinds, as usual.
- Skipping ahead past the end of an episode goes to the next one. Skipping back stops at the start.
- If a track counts as both a podcast and an audiobook, it uses the podcast settings.

## Build

```sh
make all
```

The package is `build/skip.rvx`. The Makefile uses the SDK in `sdk/` and `arm-none-eabi-` tools by default. Set `SDK=` or `CROSS_COMPILE=` to use others. The SDK needs Python 3.11 or newer.

`sdk/` is not in git. Use the `rvx-sdk` of the RepriseOS release that runs on the iPod, because a package built with a newer SDK does not load. `api = "2.12"` needs RepriseOS 0.5.4 or newer. To get the SDK of v0.5.5:

```sh
git -C /path/to/repriseos archive v0.5.5 rvx-sdk | tar -x -C /tmp && mv /tmp/rvx-sdk sdk
```

The headphone remote uses two hook sites. RepriseOS has them as named sites from API 2.23, and `main.c` tries these first. On an older RepriseOS it uses the `[[site]]` tables of `manifest.toml`, so one package works on both.

The texts are in `translations/en.toml`. To add a language, put a file with the same keys beside it, such as `de.toml`. See `sdk/docs/translations.md`.

## Release

Bump `version` in `manifest.toml`, then commit and push. Build and test from a clean tree:

```sh
make clean && make all check
```

Publish `build/skip.rvx` as a GitHub release, tagged at HEAD. Replace `1.0.0` with the version in `manifest.toml`:

```sh
gh release create v1.0.0 build/skip.rvx --target "$(git rev-parse HEAD)" --title "Skip 1.0.0" --notes "What changed"
```

Then get the new tag:

```sh
git fetch --tags origin
```

## Tests

```sh
make check
```

The tests build `main.c` for the host against a fake player. They check the skip rules, which tracks skip, the four settings, the two ways to hook the headphone remote, and that every other action stays stock. Set `SANITIZE=undefined` on a machine where the address sanitizer does not start.