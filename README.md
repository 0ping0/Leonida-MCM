<p align="center"><img src="source/brand/leonida-mcm-256.png" width="128" alt="Leonida MCM logo"></p>

# Leonida MCM — 0.1.1

**An in-game Mod Configuration Menu for GTA VI, powered by VISE.**

[Русский README](README_RU.md) · [Developer guide](examples/Leonida-MCM-Example/GETTING_STARTED.md) · [Protocol](source/PROTOCOL.md) · [License](LICENSE)

Leonida MCM gives participating mods a central, game-inspired settings screen
accessible directly from the pause menu. This is a standalone MCM interface
and framework, not a trainer, launcher or automatic editor of arbitrary mod
configuration files. A mod author explicitly opts in through the public
`mcm.v1` event protocol. The mod continues to own its settings and behavior.

## Features
- One pause-menu entry, scrollable mod tabs and categorized controls: switches,
  integer/decimal sliders, option lists, optional free keyboard bindings,
  and controller profiles.
- Explicit Apply and discard; scoped single-setting and current-tab reset.
- Local pending-intent recovery for approved edits if the game closes before
  VISE delivers a script tick. Session-only rows explicitly opt out. Optional restart-required confirmation.
- English and Russian; native backdrop and prompt atlas where available,
  with bundled OFL font/fallback visuals.
- Read-only installed-mod inventory; unadapted mods do not get fake settings.
- Annotated example package, minimal one-switch tutorial, protocol reference
  and portable validation tests.

## Screenshots

Screenshots show the original 0.1.0 layout; 0.1.1 updates footer keyboard glyphs and version detection.

**Installed mods.** Read-only inventory of detected mods. VISE package manifest versions take priority; standalone ASI/DLL file versions are read from standard PE VERSIONINFO (FileVersion, then ProductVersion). No execution, filename guesses, script parsing, or network calls. Unsupported/missing metadata remains Unknown. The inventory is bounded and updated on the existing background worker.

![Installed mods inventory in Leonida MCM](docs/screenshots/installed-mods.png)

**Configurable mod page.** Switches, sliders, option lists, a free keyboard binding and a controller profile, with explicit Apply and scoped resets.

![Example mod settings, keyboard binding and controller profile](docs/screenshots/mod-settings.png)

**Restart required.** If a mod setting needs a game restart, its developer can declare `requires_restart: true`. Leonida MCM automatically displays a clear prompt so the player knows to restart GTA VI.

![Restart-required confirmation in Leonida MCM](docs/screenshots/restart-required.png)

## Requirements

- Windows x64, GTA VI build 1.0.2.1, and [VISE](https://github.com/letilav0/VISE) host ABI 1.11 (VISE 1.2.0 or newer).
- Related project: [ViceHook](https://github.com/0x000NULL/vicehook). A separate ViceHook installation is not required for Leonida MCM.

**In-game compatibility:** VODKA Launcher 0.9.2 and VISE 1.2.2 (feature-equivalent pre-release confirmed by the author). The public-version binary was rebuilt with the 0.1.1 version label and passed offline regression tests. Version 0.1.0 was tested with VISE 1.2.1.

The MCM package does not contain the game, a runner, VISE or ViceHook.

## Install / update

Use the installable Win64 release archive, not GitHub's automatic source archive.
With the game closed, copy only the `packages/mcm` directory into the VISE
root's `packages` directory (the VISE root contains `vise_core.dll`).
The resulting path is `<VISE root>/packages/mcm/plugins/MCM.asi`.
Launch the game, open Pause and choose **Leonida MCM**.

From 0.1.0 or a prior test build, copy with replacement (same installed paths); no clean install needed. Keep VISE mod-storage files and
`%LOCALAPPDATA%/LeonidaMCM`. An optional local-only skin is not required;
preserve its `assets/local_game` folder if you prepared one yourself.
Uninstall by removing `packages/mcm` with the game closed. Do not delete
other mod packages, settings or story saves.

The optional **Leonida MCM Example** is in
`examples/Leonida-MCM-Example/packages/leonida_mcm_example`. Copy it to
`packages` only if you want to test the controls or develop a mod.

## Controls

| Action | Controller | Keyboard |
|---|---|---|
| Change mod tab | LB / RB | Q / E |
| Select row / change value | D-pad | Arrow keys |
| Toggle switch / capture keyboard binding | A | Enter |
| Apply all drafts | X (tap) | X (tap) |
| Reset selected value | X (hold) | X (hold) |
| Reset current mod tab | Y (hold) | Y (hold) |
| Back / discard unapplied drafts | B (tap) | Esc / Backspace |
| Clear keyboard binding during capture | — | Delete |

Controller input uses the host/runner's XInput mapping; individual controller
and runner combinations may differ. Exit the **pause menu** after Apply so
VISE's script ticks resume and the mods receive their settings. A restart
notice identifies settings whose runtime effect needs a game restart.

## For developers

Start with the [manual integration guide](examples/Leonida-MCM-Example/GETTING_STARTED.md)
or the [minimal one-switch tutorial](examples/Leonida-MCM-Example/tutorial/minimal_adapter.luau).
The full example shows all six setting types/use cases, validation, storage,
acknowledgements, translations, key capture and startup recovery.

Register a stable schema, respond to discover, verify each set request,
acknowledge the actual canonical preference, and unregister on unload.
Your mod remains independent and works without MCM. See [protocol reference](source/PROTOCOL.md).

### Architecture

MCM is hybrid by design: a portable C++20 core owns registration, validation,
navigation and request/acknowledgement state; the Win64 VISE adapter supplies
pause entry, rendering, input ownership and event transport. It uses its own
scrollable tabs instead of VISE's native eight-tab settings-page layout
(16 registered mods / 128 total configurable and informational rows).
No new game hooks or custom game loader are installed. Game script callbacks
are delivered only on a safe VISE script tick; MCM does not force the game to
run while paused or change another mod's settings files directly.

## Build and tests

The source is in `source/`. Win64 plugin built with LLVM-MinGW
20261215 UCRT x86-64:
```sh
cd source
x86_64-w64-mingw32-clang++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Iinclude -shared -static src/pause_overlay.cpp -lshell32 -luser32 -o MCM.asi
```
To assemble the installable package manually, stage MCM.asi under
`packages/mcm/plugins`, `source/vise.mod.json` under `packages/mcm`, and
the two files in `source/assets` under `packages/mcm/assets`.
There is intentionally no ready-to-install root packages directory in this source repository.
For CMake:
```sh
cmake -S source -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```
The install step generates `dist/packages/mcm` on a Windows plugin build.
Portable Linux checks: configure with `-DMCM_BUILD_PLUGIN=OFF`.
The optional Example tests use the Luau command-line VM (0.748):
```sh
python3 examples/Leonida-MCM-Example/tests/test_example.py /path/to/luau
python3 examples/Leonida-MCM-Example/tests/test_minimal.py /path/to/luau
```

This is a **0.x release**. Report bugs with the relevant
VISE version, game build, controller/keyboard, steps and a sanitized vise.log.
Back up your configs/saves before changing your mod setup.

## License and credits

Original MCM code is MIT. See [LICENSE](LICENSE) and
[third-party notices](THIRD_PARTY.md) for SDK, JSON, font and static-runtime
licenses. Thanks to VISE contributors and the modding community.
No game files, extracted Rockstar artwork/fonts, or private player resources
are distributed. Not affiliated with Rockstar Games, Take-Two or VISE.

### Installed-version checks (0.1.1)
The VISE 1.2.2 [package contract](https://github.com/letilav0/VISE/blob/v1.2.2/docs/modding-guide.md)
specifies the optional free-form manifest version; flat scripts have no such
field. The fixed version resource format follows Microsoft's
[PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)
and [VS_FIXEDFILEINFO](https://learn.microsoft.com/en-us/windows/win32/api/verrsrc/ns-verrsrc-vs_fixedfileinfo).
The metadata reader rejects malformed and conflicting resources and reads at
most 64 KiB from each candidate PE (file cap 128 MiB). No additional disk
roots or network operations are used. Standard numeric versions may differ
from a mod author's marketing/release tag. A missing resource never yields a
guessed version. The background inventory keeps its existing 15-second scan
interval, 512 candidates/128 rows; the game render callback does no disk I/O.

For a real-resource fixture test with LLVM-MinGW, in addition to the portable
synthetic fixture and render tests:

```sh
x86_64-w64-mingw32-windres source/tests/version_fixture.rc -O coff -o version_fixture.o
x86_64-w64-mingw32-clang++ -shared -static source/tests/version_fixture.cpp version_fixture.o -o version_fixture.asi
g++ -std=c++20 -O1 -UNDEBUG -I source/include source/tests/pause_overlay_test.cpp -pthread -o pause_test
./pause_test version_fixture.asi
```

The generated fixture is test-only and does not ship in the mod package.
