# JSON INI Example 0.1.1

A standalone, deliberately small developer example for Leonida MCM's declarative
INI route, written against the official [VISE 1.3.0
SDK](https://github.com/letilav0/VISE/tree/v1.3.0/sdk). It shows a compact HUD
at the lower right, with ten tiles and a fill bar. It does not change gameplay,
input, story saves, weather, or other packages.

**No event adapter.** The package reads its existing `settings.ini` once at
startup. Leonida MCM uses the adjacent `mcm.json` declaration to show the
settings and save approved scalar values directly to that file. The ASI
does not call MCM APIs, and it never writes the INI.

## Installation & test in GTA

1. Close the game. Install VISE 1.3.0 and Leonida MCM 0.1.3 (test build).
2. Copy the built `dist/packages/leonida_mcm_json_example/` or the prebuilt archive's `packages/leonida_mcm_json_example/` into the VISE runner's
   `packages/` directory, keeping the complete package. This has a unique ID,
   so it can coexist with the Luau and Native MCM examples.
3. Start the game. The HUD is on by default and shows 4 of 10 tiles and 50%.
   In `vise.log`, the ASI prints its parsed startup state once.
4. Open Leonida MCM > JSON INI Example. Stage Filled tiles = 8 and Fill level =
   70%, choose Apply, then return to gameplay and wait for the local INI worker.
   The HUD **does not change yet**. Check the two values in `settings.ini`,
   keeping the inline comments, and the pre-change `mcm-*.bak` backup(s).
5. Restart the game. The HUD should now show 8 tiles and 70%. Turn Show HUD off,
   Apply, wait, and restart: the HUD should be hidden. Turning it on and
   restarting brings it back. Discard must not change the file.
6. If the startup file is malformed, absent or unsafe, this example hides the
   HUD and logs one warning instead of guessing settings or writing new
   defaults. An unavailable overlay is handled without affecting the game.

The documented overlay callback draws at the lower right only while script
ticks are recent. It hides after 350 ms without a tick and does not hook the Pause menu.

If testing an update, back up your own `settings.ini` first. Remove only
`packages/leonida_mcm_json_example/` while the game is closed to uninstall.

## How to adapt your own INI-backed mod

- Keep your existing mod implementation, INI filename, stable keys, parsing and
  validation. Do not copy this example's ASI into another mod.
- Copy just `mcm.json` beside your own VISE manifest and existing INI. Set
  `"ini"`, section/key, labels, defaults and range/step to match your own
  config. Manifest ID must match its package folder.
- JSON boolean default selects a toggle; integer selects an integer slider;
  decimal selects a fractional slider. Every declared key must already exist.
- This example declares `requires_restart: true` on all three values because
  it intentionally reads the file only at startup. Set false only if your
  own code is already watching and applying changes safely.
- For live settings, non-INI storage, custom enumerations and complex behavior,
  use the event adapter instead (see the other MCM examples).
- Do not provide both routes for the same mod unless you explicitly intend
  the event registration to win. Never copy or replace another mod's INI.

This package's native entry uses the documented VISE HUD callback because the
VISE 1.3.0 Luau storage API exposes a private JSON key-value store, not arbitrary
package-local INI reads. The ASI resolves its own path and uses bounded, read-only
Win32 file access. No game-specific addresses or natives are used.

## Source and build

This folder contains the full plugin; `include/vise.h`
is the official VISE tag v1.3.0 C ABI header (MIT). License texts are supplied
in `licenses/`. The demo itself is MIT.

From this directory on a suitable Windows or cross-compilation host, with a
C++20 compiler and Windows x64 toolchain:

```sh
mkdir -p dist/packages/leonida_mcm_json_example/plugins
cp mcm.json settings.ini vise.mod.json dist/packages/leonida_mcm_json_example/
x86_64-w64-mingw32-clang++ -std=c++20 -O2 -Wall -Wextra -Werror -I include -static -shared main.cpp -o dist/packages/leonida_mcm_json_example/plugins/LeonidaMCMJsonIniExample.asi
```

A portable parser/HUD fixture works on ordinary Linux without a game:

```sh
c++ -std=c++20 -Wall -Wextra -Werror -I include tests/test_config_hud.cpp -o test_config_hud
./test_config_hud settings.ini
python3 tests/test_package.py
```

Optional actual MCM file roundtrip (uses a temporary copy and the MCM source;
never edits the shipped settings). Set MCM to the repository root (two levels above):

```sh
MCM=../..
c++ -std=c++20 -pthread -I "$MCM/source" -I "$MCM/source/include" tests/test_mcm_roundtrip.cpp -o test_mcm_roundtrip
./test_mcm_roundtrip "$(pwd)"
```

**Verification:** Win64 ASI cross-compiled; portable config/HUD fixture and
declaration/default checks cover startup, range validation, invalid INI and
visible preference effects. The actual MCM portable roundtrip also passed for
all three settings, inline comments, three backups, restart parsing and external
conflict rejection. The mock HUD is not a GTA runtime test. The prior folder-layout release was tested in GTA: Count and Level saved and reread after restart. Latest HUD heartbeat behavior is portable-tested only.

HUD visibility is gated by a recent documented VISE script tick (350 ms); this is not a direct Pause-state API. The actual hiding behavior depends on ticks stopping in Pause.
