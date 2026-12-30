# Changelog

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
