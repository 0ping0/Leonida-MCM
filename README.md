<p align="center"><img src="source/brand/leonida-mcm-256.png" width="128" alt="Leonida MCM logo"></p>

# Leonida MCM — 0.1.2

**An in-game Mod Configuration Menu for GTA VI, powered by VISE.**

[Русский README](README_RU.md) · [Developer guide](docs/DEVELOPER_GUIDE.md) · [Protocol](source/PROTOCOL.md) · [Changelog](CHANGELOG.md) · [License](LICENSE)

Leonida MCM gives explicitly participating mods one settings menu in Pause. It is not a trainer, launcher or arbitrary configuration-file editor. Authors can register settings through the existing `mcm.v1` event protocol or opt in to a small package-local INI declaration. The mod continues to own its behavior.

## What's new in 0.1.2

- Native game-style settings screen using the game's controls, navigation and footer actions through VISE. Up to 16 registered mods plus two internal pages; extra logical tabs have independent sections. An optional compatibility renderer remains for unsupported native UI or a host that cannot open the native key-capture modal.
- Optional [mod series](source/SERIES.md): multiple mods share one horizontal tab with separate member sections, without sharing settings or saves.
- [Declarative INI integration](source/DECLARATIVE_INI.md) for existing package-local scalar settings; event integration remains available for more advanced controls.
- 13 manual MCM languages and **Auto** (game language). Existing English/Russian author-provided translations are supported; unprovided mod translations fall back to their base text. [Language reference](source/LANGUAGES.md).
- Read-only installed-mod inventory with a clean native list, description and version in the right pane. Missing metadata stays Unknown.
- Explicit Apply, discard and scoped resets. Approved event settings retain bounded interrupted-intent recovery; temporary rows opt out. Restart-required preferences get a notice. A single background GitHub release check provides an update or experimental-version HUD banner; no automatic download/install.

## Requirements and verified compatibility

**Tested in GTA VI build 1.0.2.1, Windows x64, VISE 1.2.2 (host ABI 1.11).** Native UI, Apply, controller input, saved preferences across game restart and Auto detecting Russian were verified on the author's recovery baseline. The final in-game log confirmed nine logical tabs registered, the native key-capture modal, a captured binding, Apply and acknowledgment of all six Example preferences; the screenshot shows the binding in the description. Not every key combination, locale, adapter or runner has been game-tested. VISE 1.2.5 had a separate log-flood issue in that setup; compatibility with it or other host versions is not certified. Use VISE 1.2.2 for this release. The mod does not include GTA, VISE, ViceHook or a launcher; a separate ViceHook installation is not needed by MCM.

## Install / update

1. Close GTA completely. Use the installable Win64 archive, not GitHub's automatic source archive.
2. Back up the existing `packages/mcm` **outside** the VISE packages directory. Replace that package with `packages/mcm` from the archive. Keep other packages, VISE mod-storage files, saves and `%LOCALAPPDATA%/LeonidaMCM`. If you created optional `assets/local_game` files, keep them separately and restore only if needed.
3. The plugin path is `<VISE root>/packages/mcm/plugins/MCM.asi`. Launch GTA, open Pause and select **Leonida MCM**. The native screen header is the game's stock Settings title by design. Only one Pause entry is registered; its display name changes on a subsequent game restart, not by moving the row.
4. Older private probes and duplicate MCM packages must be removed from `packages` before launch. A clean reinstall of VISE is not necessary. To uninstall, close GTA and remove only `packages/mcm`.

Optional: install `examples/Leonida-MCM-Example/packages/leonida_mcm_example` separately for developer testing. It is not needed for normal use. The example uses its own settings and does not change gameplay.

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

Installed Mods is read-only and has no Apply action. With a custom remap the actual native action still applies, but hold detection may be unavailable. If using the compatibility screen (for example when a native modal is unavailable), its own displayed controls apply: Q/E or LB/RB, X tap/hold, Y hold for a group confirmation and B/Esc to go back. Follow the actual hints, not these examples, if your bindings differ.

After Apply, leave Pause and allow gameplay ticks to resume. A restart notice means a mod must activate that preference on the next launch. To switch MCM language, select it, Apply, leave Pause and reopen. Auto observes the game language without writing it; if the host cannot read it safely, the last detected language is retained for the session (English initially).

## Developer integration

Start with [the developer index](docs/DEVELOPER_GUIDE.md), [one-switch Luau tutorial](examples/Leonida-MCM-Example/tutorial/minimal_adapter.luau), or [INI declaration](source/DECLARATIVE_INI.md). The optional annotated Example 0.1.6 demonstrates persistent preferences, keybind negotiation, controller profiles and restart recovery through a visible, non-gameplay HUD. Use the existing protocol schema, validate every SET, acknowledge actual canonical values and unregister on unload. Mods remain functional without MCM.

The portable C++20 core is separate from the Win64 bridge. The latter uses documented VISE registration/events and signature-checked, scoped native settings hooks to extend logical navigation and reuse the stock Apply action. It does not patch VISE on disk, replace the game or ship a loader. Incompatible hooks or unsupported controls can select its compatibility screen. Advanced native behavior is internal, not an adapter API. See [Core API](source/CORE_API.md), [UI architecture](docs/UI_REFERENCE_DEV.md) and [Persistence](source/PERSISTENCE_CHECK.md).

## Build and tests

Source is in `source/`. The release binary was built with LLVM-MinGW 20261215 UCRT x86-64:

```sh
cd source
x86_64-w64-mingw32-clang++ -std=c++20 -fms-extensions -O2 -shared -static -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Iinclude src/pause_overlay.cpp -lshell32 -luser32 -lwinhttp -o MCM.asi
```

Alternatively, from the repository/archive root:

```sh
cmake -S source -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```

Use `-DMCM_BUILD_PLUGIN=OFF` for portable non-Windows tests. Installation creates `dist/packages/mcm` on a Windows plugin build. The ten portable regressions and selected AddressSanitizer/UndefinedBehaviorSanitizer checks passed; these are not substitutes for game tests. Run the optional Example's mock tests using the Luau VM:

```sh
python3 examples/Leonida-MCM-Example/tests/test_example.py /path/to/luau
python3 examples/Leonida-MCM-Example/tests/test_minimal.py /path/to/luau
python3 examples/Leonida-MCM-Example/tests/test_visual.py /path/to/luau
```

## Screenshots and troubleshooting

**Installed mods.** Read-only list; the selected mod's description and version are on the right.

![Native installed-mods inventory](docs/screenshots/installed-mods.png)

**Example settings.** Native switch, sliders, option lists, and keyboard-binding action; the configured key is shown in the right-hand description.

![Native Leonida MCM Example settings](docs/screenshots/mod-settings.png)

Restart-required settings display a status note below the native menu after Apply, rather than a separate full-screen window. The compatibility renderer may still use its confirmation alert.

If a tab is missing, verify adaptation, VISE version and the log. If an incompatible UI opens or errors repeat, close GTA and restore the backed-up package. Include a sanitized `vise.log`, game/VISE version, input device and reproduction steps in a bug report. Avoid sharing saves or private paths. For details see [Persistence and testing](source/PERSISTENCE_CHECK.md).

## License

MCM code is MIT. [Third-party notices](THIRD_PARTY.md) cover SDK, JSON, OFL font and static runtime. No game files, extracted Rockstar artwork/fonts, saves or private local skin are distributed. Not affiliated with Rockstar Games, Take-Two or VISE.
