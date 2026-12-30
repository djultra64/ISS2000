> This project was created with AI assistance. If that's not your cup of tea, feel free to move along.

# ISS2000 Recompiled

A community native PC port of **International Superstar Soccer 2000** for Nintendo 64, using static recompilation with [N64Recomp](https://github.com/N64Recomp/N64Recomp), [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime), and [RT64](https://github.com/rt64/rt64).

**Version 0.8.1 — Linux and Windows x86-64.** This patch corrects the proportions of players and the pitch in 16:9. [Download 0.8.1](https://github.com/djultra64/ISS2000/releases/tag/v0.8.1) or read the [release notes](docs/releases/0.8.1.md).

Independent fan project. Not affiliated with, sponsored by, or endorsed by Konami or Nintendo.

Project direction, original port work, and playtesting: **djultra64**.

**Status:** In development... SO-MANY-ALIGNMENT-ISSUES!

## Features

- Native execution of the PAL English game, including Career, training, and the original football modes.
- Original 4:3 or widescreen 16:9, with internal resolutions from the original size through 2160p.
- Original, 60, or 120 fps presentation limits, with interpolation separate from the game's simulation timing.
- In-game PC Settings using the original menu engine and artwork from your own ROM.
- Optional 2D bilinear filtering, independent of 3D texture filtering.
- Corrected enhanced-resolution sprite joins in Stadium Select, the scoreboard border, and End of 1st Half.
- Keyboard and four controller ports, with prompts for the active Xbox, PlayStation, Nintendo Switch, or keyboard layout.
- Original control types, an adapted eFootball-style Type 5, and a Free action layout in Edit Controller.
- Portable settings and saves, fullscreen, per-player vibration, and an Exit Game confirmation.
- Setup, settings and Big Picture support for [RecompLauncher](https://recomplauncher.com).
- Shared translucent projected shadows for players, officials, and the ball.
- Real historical player names in all 100 national teams and six combined teams, with [24 documented nearby-year exceptions](docs/research/pal-real-player-names.md).

## Requirements

- A legally obtained, user-supplied **Europe (English/German), revision 0** ROM. The game runs in English. Other regional revisions are not interchangeable with this build.
- An x86-64 Linux or Windows 10/11 system whose CPU supports SSE4.1.
- A graphics card and current driver with Vulkan 1.2.
- On Linux, glibc 2.35 or newer (the version in Ubuntu 22.04) with its C++ runtime library (`libstdc++` from GCC 12 or newer), and the system D-Bus library (`libdbus-1.so.3`). SDL2 is bundled.
- For 120 fps presentation, suitable hardware and display settings. A selected frame limit is not a performance guarantee.

The ROM can be a `.z64`, `.v64` or `.n64` file, or a ZIP containing exactly one of them. Other releases, such as the USA ROM, are refused. In big-endian (`.z64`) byte order, the supported ROM has SHA-256:

```
6ce6739b8ead149857c9442178a1ecd9b7f6d15b93a582c7208ca85d493817bf
```

## Download and play

1. Download the package for your operating system from [Releases](https://github.com/djultra64/ISS2000/releases). `SHA256SUMS` lists the checksums.
2. Start the game:
   - **Linux AppImage** (`ISS2000-v0.8.1-Linux-x64.AppImage`): put it in a writable folder, make it executable and run it.
   - **Linux archive** (`ISS2000-v0.8.1-Linux-x64.tar.gz`): extract the complete folder to a writable location and run `launch.sh`.
   - **Windows** (`ISS2000-v0.8.1-Windows-x64.zip`): extract the complete folder to a writable location and run `iss2000.exe`.
3. At first launch, choose your own supported ROM. Keep the imported ROM private.

Release packages contain no ROM or pre-existing save data.

### N64 USB adapters (development builds)

Connect the adapter before setup. At the main menu press **F8** and follow the
window title. Press **A** on the N64 controller you want to configure, then
release each control before the next prompt. Finish by moving the analog stick
right and then up, returning to center each time. The normal title returns when
setup finishes. **Esc** cancels without replacing the previous mapping.

The adapter must expose a joystick to SDL with separate inputs for the stick
and D-pad. The game saves one `n64-<GUID>.txt` file per SDL device model in the
data folder. Identical adapters share a mapping. Repeat F8 to replace it or
remove that file with the game closed to restore SDL defaults.

Configured adapters use the original three N64 Types in matches. Other gamepads
keep their modern layouts. **C Up** opens the exit prompt at the main menu and
**C Down** applies changes in Graphics.

### RecompLauncher

Every package includes a `recomplauncher.json` file, so [RecompLauncher](https://recomplauncher.com) can import your ROM, change display and controller settings, and start the game. Its setup asks for a `.z64`, `.n64` or `.v64` file; extract a zipped ROM first. In Big Picture mode the game starts in fullscreen for that session, without changing your saved window setting, and never opens a dialog.

### Settings, saves and logs

Settings, the imported ROM, saves and logs share one data folder. The game uses the first of these that applies:

1. The folder given with `--data-dir`.
2. The folder set by RecompLauncher (`RECOMPLAUNCHER_DATA`).
3. For the AppImage, `ISS2000-data` next to the AppImage.
4. `data` next to the executable.

The newest log is `logs/iss2000.log` in that folder; the four runs before it are kept as `iss2000.1.log` to `iss2000.4.log`. Attach the relevant log when you report a problem.

On Linux, keep the data folder on a filesystem that supports hard links, such as ext4 or Btrfs. The first ROM import fails on FAT and exFAT drives.

### Updating from 0.8.0

Your saves and settings use the same format. Keep the existing data folder when replacing the AppImage. For a portable archive, extract into a fresh folder and copy your old `data/` folder into it with the game closed.

### Updating from 0.7.x

Back up your old `data/` folder first. For a standalone package, copy its contents into the new data folder. Saves are not moved into a RecompLauncher install automatically: copy `saves/`, `graphics.json` and `input-preferences.json` into the launcher's `recompdata` folder by hand while the game is closed.

The first run converts `input-preferences.json` to a new format and keeps the original as `input-preferences.v1.json`. Version 0.7.x can't read the new format. To go back, restore the original under its old name. See the [release record](docs/releases/0.8.0.md#updating-from-07x) for details.

### Command line

| Command | Result |
| --- | --- |
| `iss2000 [--rom FILE] [--data-dir DIR]` | Play |
| `iss2000 --validate-rom FILE` | Check a ROM and exit |
| `iss2000 --prepare [--game FILE] [--data-dir DIR]` | Check and import a ROM without a window |
| `iss2000 --help`, `iss2000 --version` | Show the options or the version |

On Linux, pass the same options to `launch.sh` or the AppImage. Options that take a path also accept `--option=VALUE`. The [release record](docs/releases/0.8.0.md#command-line-and-exit-codes) lists the exit codes.

## Controls and options

Open **Option → PC Settings**. Graphics controls aspect ratio, resolution, frame limit, fullscreen, and **Filtering → 2D Original / 2D Bilinear**. Apply and save commits your changes; leaving without saving restores the saved preferences. Original filtering is the default. `Alt+Enter` switches between fullscreen and windowed at any time; use Apply and save to keep the change for the next run.

The on-screen footer follows the active input device. Xbox and Nintendo face-button positions are treated separately. Controller-family selection can be set manually per player when automatic detection is ambiguous. Football action layouts are configured in **Edit Controller**; Type 5 is an ISS adaptation, not a claim that modern compound mechanics were added.

On the keyboard, the default menu controls include arrow keys, `Z` to select, `X` to go back, and `Enter` for Start. Follow the displayed shortcuts in PC Settings, where `X` applies and saves and `Escape` goes back. Main Select shows the Exit Game shortcut and asks for confirmation.

## Validation and known issues

The [0.8.1 release record](docs/releases/0.8.1.md#verification) covers a side-by-side kickoff comparison on Linux and the checks on the release packages. Full game-mode completion, sustained 120 fps and physical testing of every controller family remain open. See the [historical acceptance record](docs/releases/1.0-acceptance.md) for earlier results.

Bilinear filtering softens the original artwork; some tiled menu plates can still show faint seams. Original filtering remains available and is the default.

Closing the game on Windows could hang in 0.7.x; version 0.8.0 fixes the cause that was found. A reported freeze when pressing Start on a DualShock 4 was not reproduced and has no confirmed cause. Full interactive Windows gameplay and audio acceptance remain pending.

With High graphics, 0.8.0 restores the crowd reaction sounds. They share the game's original 16 voices with the commentary, so the two may compete.

Goal Kick announcement alignment, goal-replay effects, and some goal overlays still need broader visual review. Super-xBR remains a separate proposal; this release keeps Original as the default and retains the legacy Bilinear option. Do not interpret an interpolated-frame counter or a successful native build as proof that every game mode is correct.

## Build and contribute

Dependency revisions are pinned in [config/dependencies.json](config/dependencies.json). Original ROMs, extracted assets, generated original game source, private saves, and execution captures must remain outside the public source tree. See the [build notes](docs/building.md), [development journal](docs/development-history.md), and [native build inputs](docs/research/native-build-inputs.md) for the supported PAL build and verification workflow.

Run the automated suite with:

```
python3 -m unittest discover -s tests -v
```

Some integration tests require private, locally generated inputs and explicitly report a skip when those inputs are unavailable. At least six test files don't match the 0.8.0 code yet; the [release record](docs/releases/0.8.0.md#verification) lists them.

## AI Disclosure

I use **OpenAI Codex** to assist with research, reverse-engineering analysis, code implementation, debugging, tests, builds, packaging, and documentation. I direct that work, contribute code reviews and ideas for implementation, evaluate the game's behavior through hands-on testing, and decide which changes and releases to accept. Validation claims remain limited to the recorded builds and scenarios.

The original game and upstream tools remain the work of their respective creators. See [CREDITS.md](CREDITS.md).

## Legal and licensing

No original ROM, extracted game artwork, audio, models, or other original game data assets are distributed in the source repository or release packages. Original assets are read from the user's own verified ROM at runtime. No ROM download links are provided.

International Superstar Soccer, Konami, Nintendo, and related names and marks belong to their respective owners. This project does not grant rights to the original game, its assets, or its trademarks. Historical player-name references do not imply endorsement by any player, team, or association.

Original project code is licensed under **GPL-3.0-or-later**; upstream components retain their own licenses. See [LICENSE](LICENSE), [NOTICE](NOTICE), [CREDITS.md](CREDITS.md), and the notices included with each package. This software is provided without warranty.
