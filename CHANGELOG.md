# Changelog

## 0.1.2

- Primary native settings interface through VISE: game-rendered tabs, independent row sections for additional logical pages, sliders, toggles, lists and stock controls. Existing protocol safety limits remain 16 modules / 128 total configurable and informational adapter rows.
- Stock Apply action on editable native pages; a supported hold stages one factory default; group reset is scoped to the focused mod; Back discards unapproved drafts. Old separately rendered Apply hint removed from the native screen. Compatibility renderer remains for unsupported native UI. Restart-required information is shown as a bottom status note in the native screen.
- Optional series metadata through the event and INI adapters: shared tab, independently owned sections, mod IDs and values.
- Native free-keybind action with documented modal, neutral release, Ctrl/Shift, Delete to clear and cancel; captured values stay draft-only. If the modal is unavailable, the existing capture remains available in the compatibility renderer. The native screen with Example, key capture and Apply/ACK of all six preferences were confirmed in-game; the stock circular action symbol remains intentionally unchanged.
- Explicit opt-in `mcm.json` for scalar settings in an existing package-local INI, checked background writes, backups and conflict rejection. Event protocol v1 remains supported unchanged; temporary and restart/startup-recovery behavior preserved. No replay of interrupted direct INI writes.
- 13 manual MCM languages plus Auto, persisted independently of game/mod settings. Only Russian has been confirmed through real Auto detection; all language choices and mapping logic covered by portable checks. External pause row stays in position; native header remains stock Settings. Auto invocation is delayed until the native page is ready, only while Auto is selected, and stops on failure.
- Read-only installed mods: authoritative manifest versions or standard PE VERSIONINFO, selected mod description and version in the information pane, no misleading stepper.
- One background GitHub Releases check; localized HUD update/experimental-version notice. No downloads or automatic installs.
- Documentation updated across player and developer guides. Optional Example 0.1.6 demonstrates preferences visually without modifying gameplay. Tested target for the recovery baseline: GTA VI 1.0.2.1 / VISE 1.2.2. All ten C++ and three Example Luau mock tests and the Win64 build pass. Individual key combinations, visual behaviors, series combinations and locales still need per-setup validation.

## 0.1.1

- Added optional `session_only` schema metadata: temporary Apply/reset requests are never written to or recovered from the durable journal. Legacy entries matching session-only settings are retired; normal Apply, acknowledgements, resets, startup recovery and restart notices are preserved.
- Added a warning for pending-journal I/O taking 5 ms or longer.
- Unified footer keyboard prompts as circular glyphs at controller size, including full Esc and Enter labels. Top Q/E, gamepad appearance, key mappings and hold/disabled behavior remain unchanged.
- Installed Mods now reads declared VISE manifest versions and standard PE fixed file/product versions for standalone ASI/DLL files. Missing, invalid or ambiguous metadata stays Unknown; duplicate shadowed entries are suppressed. Bounded metadata-only reads on the existing background worker, no code execution or new dependencies.
- Expanded offline regression tests for session-only recovery, keyboard render paths and installed-version metadata, including a real compiled VERSIONINFO fixture.

## 0.1.0 — First public release

- Standalone scrollable settings screen integrated with VISE's native pause entry.
- Portable validated event protocol, localized controls and installed-mod inventory.
- Explicit Apply/Discard, scoped immediate reset approval, keyboard capture and
  controller profiles in the opt-in Example.
- Durable pending-intent recovery, immediate restart prompt and optional safe
  startup activation of recovered preferences.
- Clear instruction to resume gameplay for ordinary settings, separate from a
  full game restart; EN/RU modder guides and tutorial.
- License notices, source code and checksum manifest included; no game assets
  or diagnostic executables shipped.
