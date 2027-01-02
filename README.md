<p align="center"><img src="docs/brand/leonida-mcm-256.png" width="128" alt="Leonida MCM logo"></p>

# Leonida MCM — 0.1.3

**An in-game Mod Configuration Menu for GTA VI, powered by VISE.**

[Русский README](README_RU.md) · [Developer guide](docs/DEVELOPER_GUIDE.md) · [Protocol](docs/PROTOCOL.md) · [Changelog](CHANGELOG.md) · [License](LICENSE)

Leonida MCM gives participating mods one settings menu in Pause. It is not a trainer, launcher or arbitrary configuration-file editor. Authors can register settings through `mcm.v1` or a package-local INI declaration. Supported ordinary INI switches can also be detected automatically with owner-controlled write access. The mod continues to own its behavior.

## What's new in 0.1.3

- Guarded Windows INI replacement uses POSIX rename semantics without releasing the verified read guard. Rejections include the stage and OS error code. Backups and conflict rejection remain in place.
- VISE native page-close notification with version/table-size checks, retaining the older host polling fallback.
- Conservative automatic discovery of ordinary INI switches with owner opt-in for the exact file; event adapters and explicit `mcm.json` take priority.
- Installed versions use the declared manifest or standard PE VERSIONINFO. A missing package version may use its single explicitly declared native plugin's VERSIONINFO. Ambiguous versions remain unknown.
- Optional author project URL (`website`) on GitHub or VISE Mods in Installed Mods. A native row action opens it in the default browser only upon deliberate activation. See [the protocol](docs/PROTOCOL.md).
- Compact version notification with the existing title/status and a small gray 12-second countdown inside. Keeps the one-time release check unchanged.
- Three independent developer examples: JSON/INI in Packages, C++ in Plugins and Luau in Scripts.

### Automatic INI settings

[Detailed guide](docs/AUTOMATIC_INI.md).

Installed Mods reports the discovered filename and number of eligible switches for active VISE packages. To enable editing, close the game and add a line `mod_id=Settings.ini` (exact package folder and INI filename) to `packages/mcm/auto-ini.txt`. Preserve any existing permissions. No author adapter or generated mod file is required.

Only unambiguous supported user-facing switches in a single ordinary top-level INI are offered. Numeric ranges, sensitive/unknown fields and ambiguous files are not guessed. The runner's global `vise.ini`, arbitrary files and legacy flat ASI/Luau configurations are excluded; their verified versions remain in the read-only inventory.

After opt-in and restart, a settings tab is available within the existing limits (up to four automatic packages). Apply writes approved values only after Pause closes, with backups and conflict checks. Restart is required. Automatic Reset restores the value read at startup, not the mod's unknown factory default. Remove the permission line and restart to disable this route.

## Features retained from 0.1.2

- Native game-style settings screen using the game's controls, navigation and footer actions through VISE. Up to 16 registered mods plus two internal pages; extra logical tabs have independent sections. An optional compatibility renderer remains for unsupported native UI or a host that cannot open the native key-capture modal.
- Optional [mod series](docs/SERIES.md): multiple mods share one horizontal tab with separate member sections, without sharing settings or saves.
- [Declarative INI integration](docs/DECLARATIVE_INI.md) for existing package-local scalar settings; event integration remains available for more advanced controls.
- 13 manual MCM languages and **Auto** (game language). Existing English/Russian author-provided translations are supported; unprovided mod translations fall back to their base text. [Language reference](docs/LANGUAGES.md).
- Read-only installed-mod inventory with a clean native list, description and version in the right pane. Missing metadata stays Unknown.
- Explicit Apply, discard and scoped resets. Approved event settings retain bounded interrupted-intent recovery; temporary rows opt out. Restart-required preferences get a notice. A single background GitHub release check provides an update or experimental-version HUD banner; no automatic download/install.

## Requirements and verified compatibility

**0.1.3 baseline: Windows x64, VISE 1.3.0, tested in GTA by the author.** All three folder-layout examples registered with Luau Watch enabled; C++ and Luau event changes were acknowledged, and the JSON adapter wrote its INI and loaded the changed values after a full restart (7 tiles / 20%). The run prepared 11 logical tabs. The compact MCM notification and normal launch were subsequently confirmed in GTA. The example HUD-visibility revision passed targeted portable tests and Win64 builds; its menu-specific behavior has not been separately confirmed. The previous 0.1.2 baseline was tested on GTA VI build 1.0.2.1 / VISE 1.2.2 (ABI 1.11), including keyboard/controller, Apply, binding capture, persistence and Auto resolving Russian. Native page-close support uses the VISE 1.3.0 API with a legacy fallback; older VISE versions have not been retested on this revision. VISE 1.2.5/1.3.0 showed a separate recurring luau-watch exception on the test setup. Not every locale, configuration or author website was tested. MCM ships no game files, VISE, ViceHook or launcher; a separate ViceHook installation is not required.

## Install / update

1. Close GTA completely. Use the installable Win64 archive, not GitHub's automatic source archive.
2. Back up the existing `packages/mcm` **outside** the VISE packages directory. Replace that package with `packages/mcm` from the archive. Keep other packages, VISE mod-storage files, saves and `%LOCALAPPDATA%/LeonidaMCM`. Preserve your existing `auto-ini.txt` permission file and optional `assets/local_game` separately and restore only if needed.
3. The plugin path is `<VISE root>/packages/mcm/plugins/MCM.asi`. Launch GTA, open Pause and select **Leonida MCM**. The native screen header is the game's stock Settings title by design. Only one Pause entry is registered; its display name changes on a subsequent game restart, not by moving the row.
4. Older private probes and duplicate MCM packages must be removed from `packages` before launch. A clean reinstall of VISE is not necessary. To uninstall, close GTA and remove only `packages/mcm`.

Optional: choose any of the [three developer examples](examples/README.md). Install prebuilt examples from the separate Examples release asset, or build from source. The main Win64 asset contains MCM only. None is required for normal use.

## Controls

Use the **game's displayed input hints** with your actual keyboard/controller mappings. On the tested keyboard the tabs use Tab/Q and Apply uses Space; on controller, bumpers change tabs and the game displays the action button. In the native settings screen:

| Action | Behavior |
|---|---|
| Move / change value | Game's normal settings navigation |
| Apply | Short press of the native Apply action; all approved drafts are queued |
| Reset selected value | Hold the mapped Apply action for about 0.7 seconds (supported Space/X or controller west input); stages default only |
| Reset settings | Stock group-reset action; only the focused mod's settings, including within a series |
| Bind key | Select the native key action (circle), release the opening input and press a key/chord; Delete clears, Cancel abandons; Apply confirms. The assigned binding is shown in the right-hand description |
| Back | Discard unapproved drafts and return |

Installed Mods does not edit preferences and has no Apply action. A row with valid author metadata can open the project website through its native action; the stock circular indicator is retained. With a custom remap the actual native action still applies, but hold detection may be unavailable. If using the compatibility screen (for example when a native modal is unavailable), its own displayed controls apply: Q/E or LB/RB, X tap/hold, Y hold for a group confirmation and B/Esc to go back. Follow the actual hints, not these examples, if your bindings differ.

After Apply, leave Pause and allow gameplay ticks to resume. A restart notice means a mod must activate that preference on the next launch. To switch MCM language, select it, Apply, leave Pause and reopen. Auto observes the game language without writing it; if the host cannot read it safely, the last detected language is retained for the session (English initially).

## Developer integration

Start with the [developer index](docs/DEVELOPER_GUIDE.md) and [examples by folder](examples/README.md): Luau 0.1.7 provides persistent preferences, input bindings and restart-required theme; native C++ 0.1.1 uses three session-only settings; JSON/INI 0.1.1 uses a declaration and restart-read INI without events. Flat ASI and Luau adapters need no package manifest. Use the existing protocol, validate SET, acknowledge actual canonical values and unregister on unload. Mods remain functional without MCM.

The portable C++20 core is separate from the Win64 bridge. The latter uses documented VISE registration/events and signature-checked, scoped native settings hooks to extend logical navigation and reuse the stock Apply action. It does not patch VISE on disk, replace the game or ship a loader. Incompatible hooks or unsupported controls can select its compatibility screen. Advanced native behavior is internal, not an adapter API. See [Core API](docs/CORE_API.md), [UI architecture](docs/UI_REFERENCE_DEV.md) and [Persistence](docs/PERSISTENCE_CHECK.md).

## Project layout

`source/` contains the MCM implementation directly; `source/include/` contains public/vendor headers, `source/tests/` the tests and fixtures, `source/assets/` the runtime font, and `source/tools/` optional build tools. All guides are in `docs/`. The three source templates sit directly in `examples/Packages`, `examples/Plugins`, and `examples/Scripts`. Runtime archives preserve the original VISE paths; this source archive contains no compiled ASI.

## Build and tests

Source is in `source/`. The release binary was built with LLVM-MinGW 20261215 UCRT x86-64:

```sh
cd source
x86_64-w64-mingw32-clang++ -std=c++20 -fms-extensions -O2 -shared -static -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Iinclude pause_overlay.cpp -lshell32 -luser32 -lwinhttp -o MCM.asi
```

Alternatively, from the repository/archive root:

```sh
cmake -S source -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```

Use `-DMCM_BUILD_PLUGIN=OFF` for portable non-Windows tests. Installation creates `dist/packages/mcm` on a Windows plugin build. The 0.1.3 baseline passed eleven portable regressions; selected earlier integration revisions passed AddressSanitizer/UndefinedBehaviorSanitizer. The notice revision passed the targeted overlay regression and Win64 build. These checks are not substitutes for game tests. Run the optional Example's mock tests using the Luau VM:

```sh
python3 examples/Scripts/tests/test_example.py /path/to/luau
python3 examples/Scripts/tests/test_minimal.py /path/to/luau
python3 examples/Scripts/tests/test_visual.py /path/to/luau
```

## Screenshots and troubleshooting

Screenshots below show the previously tested native UI; they are not screenshots of the new version notification.

**Installed mods.** The selected mod's description and version are on the right. A linked row shows its domain and opens the system browser only on explicit activation. See [website metadata](docs/PROTOCOL.md#registration-schema).

![Native installed-mods inventory](docs/screenshots/installed-mods.png)

**Example settings.** Native switch, sliders, option lists, and keyboard-binding action; the configured key is shown in the right-hand description.

![Native Leonida MCM Example settings](docs/screenshots/mod-settings.png)

Restart-required settings display a status note below the native menu after Apply, rather than a separate full-screen window. The compatibility renderer may still use its confirmation alert.

If a script tab is missing, verify that Luau Watch is enabled in VISE and restart GTA; verify adapter registration, VISE version and the log. A repeated `0xC000001D` during `luau-watch` was observed in the VISE/game module even on 1.3.0; it is not an INI-save error, and its root cause is not established. If an incompatible UI opens or errors repeat, close GTA and restore the backed-up package. Include a sanitized `vise.log`, game/VISE version, input device and reproduction steps in a bug report. Avoid sharing saves or private paths. For details see [Persistence and testing](docs/PERSISTENCE_CHECK.md).

## License

MCM code is MIT. [Third-party notices](THIRD_PARTY.md) cover SDK, JSON, OFL font and static runtime. No game files, extracted Rockstar artwork/fonts, saves or private local skin are distributed. Not affiliated with Rockstar Games, Take-Two or VISE.
